#include "own/net/tcp.h"
#include "myMacros.h"
PUB int tcp_open(void) { return tcp_state; }
PKG int tcp_state = 1;
