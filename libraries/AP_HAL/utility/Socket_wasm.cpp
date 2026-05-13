/*
  WASM socket implementation - replaces POSIX sockets with JS-accessible buffers.
  Used by ArduPilot's JSON backend to communicate with the browser physics engine.
*/
#ifdef __EMSCRIPTEN__

#include <AP_HAL/AP_HAL.h>
#include "Socket_native.h"
#include <cstring>
#include <cstdio>
#include <emscripten.h>

// Shared buffers accessible from JS via Emscripten heap
static uint8_t wasm_send_buf[4096];
static volatile uint32_t wasm_send_len = 0;
static uint8_t wasm_recv_buf[4096];
static volatile uint32_t wasm_recv_len = 0;
static volatile bool wasm_recv_ready = false;

extern "C" {

EMSCRIPTEN_KEEPALIVE
uint8_t* wasm_get_send_buf(void) { return wasm_send_buf; }

EMSCRIPTEN_KEEPALIVE
uint32_t wasm_get_send_len(void) { return wasm_send_len; }

EMSCRIPTEN_KEEPALIVE
void wasm_clear_send(void) { wasm_send_len = 0; }

EMSCRIPTEN_KEEPALIVE
uint8_t* wasm_get_recv_buf(void) { return wasm_recv_buf; }

EMSCRIPTEN_KEEPALIVE
void wasm_set_recv_data(uint32_t len) {
    wasm_recv_len = len;
    wasm_recv_ready = true;
}

EMSCRIPTEN_KEEPALIVE
uint32_t wasm_get_recv_buf_size(void) { return sizeof(wasm_recv_buf); }

}

SocketAPM_native::SocketAPM_native(bool _datagram) :
    datagram(_datagram), fd(0)
{
}

SocketAPM_native::SocketAPM_native(bool _datagram, int _fd) :
    datagram(_datagram), fd(_fd)
{
}

SocketAPM_native::~SocketAPM_native()
{
}

bool SocketAPM_native::connect(const char *address, uint16_t port)
{
    connected = true;
    return true;
}

bool SocketAPM_native::connect_timeout(const char *address, uint16_t port, uint32_t timeout_ms)
{
    connected = true;
    return true;
}

bool SocketAPM_native::bind(const char *address, uint16_t port)
{
    return true;
}

bool SocketAPM_native::reuseaddress() const
{
    return true;
}

bool SocketAPM_native::set_blocking(bool blocking) const
{
    return true;
}

bool SocketAPM_native::set_cloexec() const
{
    return true;
}

void SocketAPM_native::set_broadcast(void) const
{
}

ssize_t SocketAPM_native::send(const void *pkt, size_t size) const
{
    if (size > sizeof(wasm_send_buf)) size = sizeof(wasm_send_buf);
    memcpy(wasm_send_buf, pkt, size);
    wasm_send_len = size;

    EM_ASM({
        if (typeof Module['_onServoData'] === 'function') {
            Module['_onServoData']();
        } else if (typeof globalThis['_wasmOnServo'] === 'function') {
            globalThis['_wasmOnServo']();
        }
    });

    return size;
}

ssize_t SocketAPM_native::sendto(const void *buf, size_t size, const char *address, uint16_t port)
{
    return send(buf, size);
}

ssize_t SocketAPM_native::sendto(const void *buf, size_t size, uint32_t address, uint16_t port)
{
    return send(buf, size);
}

ssize_t SocketAPM_native::recv(void *pkt, size_t size, uint32_t timeout_ms)
{
    if (wasm_recv_ready && wasm_recv_len > 0) {
        size_t copy_len = wasm_recv_len < size ? wasm_recv_len : size;
        memcpy(pkt, wasm_recv_buf, copy_len);
        wasm_recv_len = 0;
        wasm_recv_ready = false;
        return copy_len;
    }

    emscripten_sleep(16);

    if (!wasm_recv_ready || wasm_recv_len == 0) {
        return -1;
    }
    size_t copy_len = wasm_recv_len < size ? wasm_recv_len : size;
    memcpy(pkt, wasm_recv_buf, copy_len);
    wasm_recv_len = 0;
    wasm_recv_ready = false;
    return copy_len;
}

void SocketAPM_native::last_recv_address(const char *&ip_addr, uint16_t &port) const
{
    static const char addr[] = "127.0.0.1";
    ip_addr = addr;
    port = 9002;
}

const char *SocketAPM_native::last_recv_address(char *ip_addr_buf, uint8_t buflen, uint16_t &port) const
{
    strncpy(ip_addr_buf, "127.0.0.1", buflen);
    port = 9002;
    return ip_addr_buf;
}

bool SocketAPM_native::last_recv_address(uint32_t &ip_addr, uint16_t &port) const
{
    ip_addr = 0x7f000001;
    port = 9002;
    return true;
}

bool SocketAPM_native::pollin(uint32_t timeout_ms)
{
    if (wasm_recv_ready) return true;
    emscripten_sleep(16);
    return wasm_recv_ready;
}

bool SocketAPM_native::pollout(uint32_t timeout_ms)
{
    return true;
}

bool SocketAPM_native::listen(uint16_t backlog) const
{
    return true;
}

void SocketAPM_native::close(void)
{
    fd = -1;
}

SocketAPM_native *SocketAPM_native::accept(uint32_t timeout_ms)
{
    return nullptr;
}

SocketAPM_native *SocketAPM_native::duplicate(void)
{
    return new SocketAPM_native(datagram, fd);
}

const char *SocketAPM_native::inet_addr_to_str(uint32_t addr, char *dst, uint16_t len)
{
    snprintf(dst, len, "%u.%u.%u.%u",
             (addr >> 24) & 0xff, (addr >> 16) & 0xff,
             (addr >> 8) & 0xff, addr & 0xff);
    return dst;
}

uint32_t SocketAPM_native::inet_str_to_addr(const char *ipstr)
{
    uint32_t a, b, c, d;
    if (sscanf(ipstr, "%u.%u.%u.%u", &a, &b, &c, &d) != 4) return 0;
    return (a << 24) | (b << 16) | (c << 8) | d;
}

#endif // __EMSCRIPTEN__
