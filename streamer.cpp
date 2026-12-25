#include "streamer.h"
#include "shout_handler.h"
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <vorbis/vorbisenc.h>
#include <ogg/ogg.h>
#include <atomic>
#include <cerrno>
#include <stdexcept>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

namespace {
constexpr uint32_t RATE = 48000, CHANNELS = 2;
constexpr size_t FRAME_BYTES = CHANNELS * sizeof(int16_t);
constexpr size_t MAX_BYTES = RATE * FRAME_BYTES * 2;
std::atomic<bool> running{false}, stop_requested{false};
std::mutex status_mutex, worker_mutex;
std::thread worker;
std::string status = "Stopped";

void update_status(const std::string &s) {
    std::lock_guard<std::mutex> lock(status_mutex);
    if (status != s) { status = s; std::cerr << "PipeCast: " << s << '\n'; }
}

class Encoder {
    vorbis_info info{};
    vorbis_comment comment{};
    vorbis_dsp_state dsp{};
    vorbis_block block{};
    ogg_stream_state ogg{};
    bool have_info=false, have_comment=false, have_dsp=false, have_block=false, have_ogg=false;
    uint32_t frames_since_flush=0;
    bool send_page(ogg_page &page) {
        // libshout returns a status code, not a byte count.
        return shout_send(shout_stream,page.header,page.header_len)==SHOUTERR_SUCCESS &&
               shout_send(shout_stream,page.body,page.body_len)==SHOUTERR_SUCCESS;
    }
    bool drain(bool flush) {
        ogg_packet packet{};
        ogg_page page{};
        while (vorbis_analysis_blockout(&dsp,&block)==1) {
            if (vorbis_analysis(&block,nullptr) != 0 || vorbis_bitrate_addblock(&block)!=0) return false;
            while (vorbis_bitrate_flushpacket(&dsp,&packet)) {
                if (ogg_stream_packetin(&ogg,&packet)!=0) return false;
                while (ogg_stream_pageout(&ogg,&page)) if (!send_page(page)) return false;
            }
        }
        if (flush) while (ogg_stream_flush(&ogg,&page)) if (!send_page(page)) return false;
        return true;
    }
public:
    ~Encoder() {
        if (have_ogg) ogg_stream_clear(&ogg);
        if (have_block) vorbis_block_clear(&block);
        if (have_dsp) vorbis_dsp_clear(&dsp);
        if (have_comment) vorbis_comment_clear(&comment);
        if (have_info) vorbis_info_clear(&info);
    }
    bool init() {
        vorbis_info_init(&info); have_info=true;
        if (vorbis_encode_init_vbr(&info,CHANNELS,RATE,0.4f)!=0) return false;
        vorbis_comment_init(&comment); have_comment=true;
        vorbis_comment_add_tag(&comment,const_cast<char*>("ENCODER"),const_cast<char*>("PipeCast"));
        if (vorbis_analysis_init(&dsp,&info)!=0) return false;
        have_dsp=true;
        if (vorbis_block_init(&dsp,&block)!=0) return false;
        have_block=true;
        if (ogg_stream_init(&ogg,static_cast<int>(std::random_device{}()))!=0) return false;
        have_ogg=true;
        ogg_packet header{}, comments{}, codebook{};
        ogg_page page{};
        if (vorbis_analysis_headerout(&dsp,&comment,&header,&comments,&codebook)!=0) return false;
        if (ogg_stream_packetin(&ogg,&header)!=0 || ogg_stream_packetin(&ogg,&comments)!=0 ||
            ogg_stream_packetin(&ogg,&codebook)!=0) return false;
        while (ogg_stream_flush(&ogg,&page)) if (!send_page(page)) return false;
        return true;
    }
    bool write(const std::vector<uint8_t> &bytes) {
        const auto frames=static_cast<int>(bytes.size()/FRAME_BYTES);
        if (!frames) return true;
        float **pcm=vorbis_analysis_buffer(&dsp,frames);
        if (!pcm) return false;
        for (int i=0;i<frames;++i) for (unsigned c=0;c<CHANNELS;++c) {
            const size_t k=static_cast<size_t>(i)*FRAME_BYTES+c*2;
            const uint16_t raw=static_cast<uint16_t>(bytes[k]) |
                               static_cast<uint16_t>(bytes[k+1])<<8;
            const int sample=raw<32768 ? raw : static_cast<int>(raw)-65536;
            pcm[c][i]=static_cast<float>(sample)/32768.0f;
        }
        // Force regular short Ogg pages even for very compressible silence.
        // This keeps a live listener supplied without waiting on page size.
        frames_since_flush+=static_cast<uint32_t>(frames);
        const bool flush=frames_since_flush>=RATE/2;
        if(flush)frames_since_flush%=RATE/2;
        return vorbis_analysis_wrote(&dsp,frames)==0 && drain(flush);
    }
    bool finish() {return vorbis_analysis_wrote(&dsp,0)==0 && drain(true);}
};

struct Capture {
    pw_stream *stream=nullptr;
    bool format_ready=false, failed=false;
    std::vector<uint8_t> bytes;
    Capture() { bytes.reserve(MAX_BYTES); }
};
void on_state(void *userdata,pw_stream_state,pw_stream_state state,const char *error) {
    auto &c=*static_cast<Capture*>(userdata);
    if (state==PW_STREAM_STATE_ERROR) {
        c.failed=true; update_status(std::string("PipeWire error: ")+(error?error:"unknown"));
    } else if (state==PW_STREAM_STATE_PAUSED) update_status("Waiting for audio");
    else if (state==PW_STREAM_STATE_STREAMING) update_status("Audio connected");
}
void on_format(void *userdata,uint32_t id,const spa_pod *param) {
    auto &c=*static_cast<Capture*>(userdata);
    if(id!=SPA_PARAM_Format) return;
    c.format_ready=false;
    if(!param) return;
    spa_audio_info_raw info{};
    if(spa_format_audio_raw_parse(param,&info)<0 || info.format!=SPA_AUDIO_FORMAT_S16_LE ||
       info.rate!=RATE || info.channels!=CHANNELS) {
        c.failed=true; update_status("Unsupported negotiated audio format"); return;
    }
    // Copy parsed values, never retain the borrowed SPA parameter pointer.
    c.format_ready=true;
}
void on_process(void *userdata) {
    auto &c=*static_cast<Capture*>(userdata);
    pw_buffer *b=pw_stream_dequeue_buffer(c.stream);
    if(!b) return;
    // Not a real-time callback: RT_PROCESS is deliberately not requested.
    // Buffer is always returned to PipeWire, including error/empty paths.
    if(c.format_ready && b->buffer && b->buffer->n_datas>0) {
        const auto &d=b->buffer->datas[0];
        if(d.data && d.chunk && d.maxsize && !(d.chunk->flags&SPA_CHUNK_FLAG_CORRUPTED)) {
            size_t size=std::min(d.chunk->size,d.maxsize);
            size-=size%FRAME_BYTES;
            size_t room=MAX_BYTES-c.bytes.size();
            size=std::min(size,room-room%FRAME_BYTES);
            const size_t offset=d.chunk->offset%d.maxsize;
            const size_t first=std::min(size,static_cast<size_t>(d.maxsize)-offset);
            const auto *p=static_cast<const uint8_t*>(d.data);
            if (size) {
                // Older PipeWire (including Ubuntu 22.04) does not advertise
                // the EMPTY flag; capture the buffer normally on those headers.
#ifdef SPA_CHUNK_FLAG_EMPTY
                if(d.chunk->flags&SPA_CHUNK_FLAG_EMPTY) c.bytes.insert(c.bytes.end(),size,0);
                else
#endif
                {
                    c.bytes.insert(c.bytes.end(),p+offset,p+offset+first);
                    c.bytes.insert(c.bytes.end(),p,p+size-first);
                }
            }
        }
    }
    pw_stream_queue_buffer(c.stream,b);
}

struct Options {std::string host,port,user,password,mount,target; bool monitor,auto_connect;};
void run_stream(Options options) {
    pw_main_loop *main_loop=nullptr;
    Capture capture;
    bool pw_started=false, shout_started=false, encoder_ready=false;
    Encoder encoder;
    bool success=false;
    try {
        update_status("Creating PipeWire capture");
        pw_init(nullptr,nullptr); pw_started=true;
        main_loop=pw_main_loop_new(nullptr);
        if(!main_loop) throw std::runtime_error("PipeWire main loop creation failed");
        auto *loop=pw_main_loop_get_loop(main_loop);
        pw_stream_events events{};
        events.version=PW_VERSION_STREAM_EVENTS; events.state_changed=on_state;
        events.param_changed=on_format; events.process=on_process;
        auto *props=pw_properties_new(PW_KEY_MEDIA_TYPE,"Audio",PW_KEY_MEDIA_CATEGORY,"Capture",
              PW_KEY_MEDIA_ROLE,"Music",PW_KEY_NODE_NAME,"PipeCast",PW_KEY_NODE_DESCRIPTION,"PipeCast Icecast capture",nullptr);
        if(!props) throw std::runtime_error("Could not create PipeWire properties");
        if(!options.target.empty()) pw_properties_set(props,PW_KEY_TARGET_OBJECT,options.target.c_str());
        if(options.monitor) pw_properties_set(props,PW_KEY_STREAM_CAPTURE_SINK,"true");
        pw_properties_set(props,PW_KEY_NODE_AUTOCONNECT,options.auto_connect?"true":"false");
        pw_properties_set(props,"adapter.auto-port-config","{ mode = dsp monitor = false position = preserve }");
        capture.stream=pw_stream_new_simple(loop,"PipeCast",props,&events,&capture);
        if(!capture.stream) throw std::runtime_error("Could not create PipeWire stream");
        uint8_t buffer[1024];
        spa_pod_builder builder=SPA_POD_BUILDER_INIT(buffer,sizeof(buffer));
        spa_audio_info_raw raw{};
        raw.format=SPA_AUDIO_FORMAT_S16_LE;raw.channels=CHANNELS;raw.rate=RATE;
        raw.position[0]=SPA_AUDIO_CHANNEL_FL;raw.position[1]=SPA_AUDIO_CHANNEL_FR;
        const spa_pod *params[]={spa_format_audio_raw_build(&builder,SPA_PARAM_EnumFormat,&raw)};
        if(pw_stream_connect(capture.stream,PW_DIRECTION_INPUT,PW_ID_ANY,
              static_cast<pw_stream_flags>(PW_STREAM_FLAG_MAP_BUFFERS|(options.auto_connect?PW_STREAM_FLAG_AUTOCONNECT:0)),params,1)<0)
            throw std::runtime_error("Could not connect PipeWire capture");
        update_status("Waiting for audio");
        pw_loop_enter(loop);
        while(!stop_requested.load()&&!capture.failed) {
            int result=pw_loop_iterate(loop,50);
            if(result<0&&result!=-EINTR) {capture.failed=true;update_status("PipeWire event loop failed");break;}
            if(!capture.bytes.empty()) {
                if(!encoder_ready) {
                    // The patchbay node can wait indefinitely without publishing an empty mount.
                    update_status("Connecting to Icecast");
                    shout_init(); shout_started=true;
                    if(init_shout(options.host.c_str(),options.port.c_str(),options.user.c_str(),options.password.c_str(),options.mount.c_str())<0) {
                        capture.failed=true;update_status("Icecast connection failed");break;
                    }
                    if(!encoder.init()){capture.failed=true;update_status("Ogg/Vorbis header transmission failed");break;}
                    encoder_ready=true;update_status("Streaming to Icecast");
                }
                if(!encoder.write(capture.bytes)){capture.failed=true;update_status("Icecast send failed");break;}
                capture.bytes.clear();
            }
        }
        pw_loop_leave(loop);
        success=!capture.failed;
        // Stop callbacks before encoder shutdown; drain all captured audio.
        pw_stream_disconnect(capture.stream);
        if(success && encoder_ready && !capture.bytes.empty()) success=encoder.write(capture.bytes);
        if(success && encoder_ready)success=encoder.finish();
        if(!success && !capture.failed)update_status("Icecast finalization failed");
    } catch(const std::exception &e) {update_status(e.what());}
    if(capture.stream)pw_stream_destroy(capture.stream);
    if(main_loop)pw_main_loop_destroy(main_loop);
    if(pw_started)pw_deinit();
    if(shout_started){close_shout();shout_shutdown();}
    if(success)update_status("Stopped");
    running.store(false);
}
}

bool startStream(const char *server,const char *port,const char *user,
                 const char *password,const char *mount,const char *target,bool monitor,bool auto_connect) {
    std::lock_guard<std::mutex> lock(worker_mutex);
    if(running.load())return false;
    if(worker.joinable())worker.join();
    stop_requested.store(false);running.store(true);
    update_status("Starting");
    try {worker=std::thread(run_stream,Options{server,port,user,password,mount,target?target:"",monitor,auto_connect});}
    catch(const std::exception &e){running.store(false);update_status(e.what());return false;}
    return true;
}
void stopStream(){if(running.load()){stop_requested.store(true);update_status("Stopping");}}
void shutdownStream(){std::lock_guard<std::mutex> lock(worker_mutex);stop_requested.store(true);if(worker.joinable())worker.join();}
bool streamRunning(){return running.load();}
std::string streamStatus(){std::lock_guard<std::mutex> lock(status_mutex);return status;}
