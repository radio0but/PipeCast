#ifndef SHOUT_HANDLER_H
#define SHOUT_HANDLER_H
#include <shout/shout.h>
extern shout_t *shout_stream;
int init_shout(const char *server, const char *port, const char *user,
               const char *password, const char *mount_point);
void close_shout();
#endif
