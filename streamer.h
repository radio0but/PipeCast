#ifndef STREAMER_H
#define STREAMER_H
#include <string>
bool startStream(const char *server, const char *port, const char *user,
                 const char *password, const char *mount_point,
                 const char *target = nullptr, bool capture_monitor = false, bool auto_connect = false);
void stopStream();
void shutdownStream();
bool streamRunning();
std::string streamStatus();
#endif
