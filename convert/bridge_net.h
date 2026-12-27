// The program's sockets. Each is a Mac descriptor that never blocks: whether the program thinks it does is kept here, and
// a call that has to wait lets its other threads run meanwhile.
#ifndef BRIDGE_NET_H
#define BRIDGE_NET_H

#include "threads.h"

#include <winsock2.h>
#undef setsockopt
#undef getsockopt
#undef recvfrom
#undef getsockname
#undef getpeername
#undef accept
#undef select

#include <cerrno>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

// What a program can ask to be told about, in Windows' numbers.
enum : uint32_t { NEWS_READ = 1, NEWS_WRITE = 2, NEWS_OOB = 4, NEWS_ACCEPT = 8, NEWS_CONNECT = 16, NEWS_CLOSE = 32, NEWS_COUNT = 10 };
enum : unsigned { CAN_READ = 1, CAN_WRITE = 2, HAS_FAILED = 4 };
enum : int { WINDOWS_INET6 = 23, IO_PENDING = 997, IO_INCOMPLETE = 996, IO_ABORTED = 995 };

struct Socket {
    int kind = 0; // SOCK_STREAM and so on
    bool blocking = true, listening = false, connected = false;
    bool connecting = false, refused = false, connect_news = false;
    int failed = 0; // why it could not connect, for SO_ERROR
    uint32_t receive_limit = 0, send_limit = 0; // milliseconds, 0 for none
    // WSAAsyncSelect and WSAEventSelect: news is told once, until the program does what makes it worth telling again.
    uint32_t wanted = 0, told = 0, window = 0, message = 0, happened = 0;
    uint32_t errors[NEWS_COUNT] = {};
    HANDLE event = nullptr;
};
extern std::unordered_map<int, Socket> net_sockets;

struct Piece { uint32_t address, size; }; // of the program's memory
struct Outcome { int64_t bytes; int error; }; // bytes is -1 with a Windows error number

Socket *net_socket(uint32_t number);
void net_finish(Cpu *c, Outcome outcome, size_t arguments);
void net_fail(Cpu *c, int error, size_t arguments, uint32_t result = 0xffffffffu);
bool net_wait(std::function<bool()> ready, uint32_t milliseconds);
unsigned net_state(int fd, Socket &s); // CAN_* and HAS_FAILED, without waiting

socklen_t net_address(uint32_t guest, int length, sockaddr_storage &out); // 0 when it is not one
int net_write_address(const sockaddr *from, uint32_t guest, int capacity); // the size it needs

Outcome net_receive(int fd, Socket &s, const std::vector<Piece> &pieces, uint32_t flags, sockaddr_storage *from, bool may_wait);
Outcome net_send(int fd, Socket &s, const std::vector<Piece> &pieces, uint32_t flags, const sockaddr_storage *to, socklen_t to_length);
void net_forget(int fd); // its unfinished receives, when it is closed

struct Host { int error = 0; std::string name; std::vector<uint32_t> addresses; };
Host net_look_up(const std::string &name); // the program's other threads run while it is asked for
uint32_t net_write_host(const Host &host, uint32_t at, uint32_t room); // a hostent; returns the size it needs
#endif
