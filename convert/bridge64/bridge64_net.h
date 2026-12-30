// The sockets of a 64-bit program. As in bridge_net.h, each is a Mac descriptor that never blocks: whether the program thinks
// it does is kept here, and a call that has to wait lets its other threads run meanwhile.
#ifndef CONVERT_BRIDGE64_NET_H
#define CONVERT_BRIDGE64_NET_H

#include <winsock2.h>
#undef setsockopt
#undef getsockopt
#undef recvfrom
#undef getsockname
#undef getpeername
#undef accept
#undef select

#include "threads64.h"

#include <cerrno>
#include <unordered_map>

// What a program can ask to be told about, in Windows' numbers.
enum : uint32_t { NEWS_READ = 1, NEWS_WRITE = 2, NEWS_OOB = 4, NEWS_ACCEPT = 8, NEWS_CONNECT = 16, NEWS_CLOSE = 32, NEWS_COUNT = 10 };
enum : unsigned { CAN_READ = 1, CAN_WRITE = 2, HAS_FAILED = 4 };
enum : int { WINDOWS_INET6 = 23, IO_PENDING = 997, IO_INCOMPLETE = 996, IO_ABORTED = 995 };

struct Socket64 {
    int kind = 0; // SOCK_STREAM and so on
    bool blocking = true, listening = false, connected = false;
    bool connecting = false, refused = false, connect_news = false;
    int failed = 0; // why it could not connect, for SO_ERROR
    uint32_t receive_limit = 0, send_limit = 0; // milliseconds, 0 for none
    // WSAAsyncSelect and WSAEventSelect: news is told once, until the program does what makes it worth telling again.
    uint32_t wanted = 0, told = 0, message = 0, happened = 0;
    uint32_t errors[NEWS_COUNT] = {};
    HWND window = nullptr;
    HANDLE event = nullptr;
};
extern std::unordered_map<int, Socket64> net_sockets64;

struct Piece64 { uint32_t size; char *data; }; // WSABUF
struct Outcome64 { int64_t bytes; int error; }; // bytes is -1 with a Windows error number
struct AddressOut64 { void *address; int *size; };

Socket64 *net_socket64(uint64_t number); // sets the error when there is none
int net_fails64(int error); // -1, with the error set
int net_answer64(int result); // of a Mac call, whose error it takes over
bool net_wait64(std::function<bool()> ready, uint32_t milliseconds, const char *what);
unsigned net_state64(int fd, Socket64 &s); // CAN_* and HAS_FAILED, without waiting

socklen_t net_address64(const void *from, int length, sockaddr_storage &out); // 0 when it is not one
int net_write_address64(const sockaddr *from, void *to, int capacity); // the size it needs
void net_give_address64(const sockaddr_storage &from, const AddressOut64 &to);

Outcome64 net_receive64(int fd, Socket64 &s, const std::vector<Piece64> &pieces, uint32_t flags, sockaddr_storage *from, bool may_wait);
Outcome64 net_send64(int fd, Socket64 &s, const std::vector<Piece64> &pieces, uint32_t flags, const sockaddr_storage *to, socklen_t to_length);
void net_forget64(int fd); // its unfinished receives, when it is closed

struct Host64 { int error = 0; std::string name; std::vector<uint32_t> addresses; };
Host64 net_look_up64(const std::string &name); // the program's other threads run while it is asked for
uint32_t net_write_host64(const Host64 &host, void *at, uint32_t room); // a hostent; returns the size it needs


#endif
