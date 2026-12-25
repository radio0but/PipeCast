#include "shout_handler.h"
#include <cerrno>
#include <cstdlib>
#include <iostream>
shout_t *shout_stream = nullptr;

void close_shout() {
    if (shout_stream) {
        shout_close(shout_stream);
        shout_free(shout_stream);
        shout_stream = nullptr;
    }
}

int init_shout(const char *server, const char *port, const char *user,
               const char *password, const char *mount_point) {
    char *end = nullptr;
    errno = 0;
    long p = std::strtol(port, &end, 10);
    if (errno || !end || *end || p < 1 || p > 65535 ||
        !server[0] || !user[0] || mount_point[0] != '/') return -1;
    shout_stream = shout_new();
    if (!shout_stream) return -1;
    if (shout_set_host(shout_stream, server) != SHOUTERR_SUCCESS ||
        shout_set_port(shout_stream, static_cast<unsigned short>(p)) != SHOUTERR_SUCCESS ||
        shout_set_user(shout_stream, user) != SHOUTERR_SUCCESS ||
        shout_set_password(shout_stream, password) != SHOUTERR_SUCCESS ||
        shout_set_content_format(shout_stream, SHOUT_FORMAT_OGG, SHOUT_USAGE_AUDIO, nullptr) != SHOUTERR_SUCCESS ||
        shout_set_protocol(shout_stream, SHOUT_PROTOCOL_HTTP) != SHOUTERR_SUCCESS ||
        shout_set_mount(shout_stream, mount_point) != SHOUTERR_SUCCESS ||
        shout_open(shout_stream) != SHOUTERR_SUCCESS) {
        std::cerr << "Icecast connection failed: " << shout_get_error(shout_stream) << '\n';
        close_shout();
        return -1;
    }
    return 0;
}
