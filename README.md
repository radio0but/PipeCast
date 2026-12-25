# PipeCast

PipeCast is a small Linux desktop client for routing PipeWire audio to an Icecast
server as stereo Ogg/Vorbis. It is intended for recording and live mixing
workflows where the source is selected in a patchbay rather than tied to a
particular microphone or audio interface.

![PipeCast desktop interface, with Icecast connection settings and PipeWire routing options](docs/pipecast-interface.png)

## Download for Linux

See [GitHub Releases](https://github.com/radio0but/PipeCast/releases) for
prebuilt x86_64 Linux packages when available. Choose the package built for your
distribution: Debian/Ubuntu (`.deb`), Fedora/openSUSE (`.rpm`), or Arch
(`.pkg.tar.zst`). Ubuntu-based and Arch-based distributions may use the
corresponding packages if their runtime libraries are compatible. The matching
tar.gz archives contain the executable and README; they still require the
distribution's Qt 5, PipeWire, libshout, Ogg and Vorbis runtime libraries.

PipeCast is Linux-only; PipeWire must be running in your desktop session.
Preview packages are unsigned; verify the SHA256SUMS published with the release.
Other distributions and architectures can build from source below.

## Build

Requirements: CMake, a C++11 compiler, Qt 5 Widgets, pkg-config, PipeWire,
libshout, libogg, libvorbis and libvorbisenc development files.

On Debian/Ubuntu:

```sh
sudo apt install build-essential cmake pkg-config qtbase5-dev libpipewire-0.3-dev libshout3-dev libogg-dev libvorbis-dev
mkdir -p build
cd build
cmake ..
cmake --build .
./pipecast
```

The build uses pkg-config imported targets instead of hard-coded library paths,
so multiarch library directories are supported.

## Stream from your patchbay

1. Enter the Icecast host (without an HTTP scheme), port, source username,
   password and a mount point beginning with `/`, such as `/pipecast.ogg`.
   Use a separate mount when testing alongside an existing broadcast.
2. Click **Start streaming**. By default PipeCast does not connect any audio
   source automatically. Its PipeWire node exposes two inputs, `PipeCast:input_FL`
   and `PipeCast:input_FR`.
3. In qpwgraph, Helvum, or QjackCtl when using PipeWire's JACK compatibility,
   connect your desired stereo mix outputs to those inputs. The Icecast source
   connection starts when capture frames arrive. Alternatively, enable automatic
   connection and optionally enter a PipeWire node name; select monitor capture
   if you want a sink's monitor ports.
4. Confirm **Streaming to Icecast** and verify the mount from a listener.
5. Click **Stop streaming** to finish the Ogg stream and release the connection.

The source connection and encoder run on a separate worker, so starting or
stopping does not run the PipeWire event loop on the Qt GUI thread. Audio is
negotiated as 48 kHz stereo signed 16-bit PCM and encoded to Ogg/Vorbis. PipeCast
does not store connection credentials; passwords are masked in the form.

## Current state

This is a functional development preview, not a production-certified live
broadcast tool. The portable build has been verified on Debian 13 and the
capture/encoding pipeline on a PipeWire graph with two manually linked silent
test ports and a separate Icecast mount (decoded Ogg/Vorbis, 48 kHz stereo,
clean stop). Longer live sessions, reconnect handling, and real audio hardware
workflows still need sustained testing.

Contributions and reproducible bug reports are welcome.
