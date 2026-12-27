/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "service_talk.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <memory>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

constexpr milliseconds ConnectTime{1500};
constexpr milliseconds FirstWordsTime{1500};
constexpr milliseconds AnswerTime{3000};
// A small processor on both sides.
constexpr milliseconds HandshakeTime{8000};
// After the first bytes, the rest comes at once or not at all.
constexpr milliseconds QuietTime{400};
// Also for those that send one byte at a time.
constexpr milliseconds LongestAnswer{5000};
constexpr long StepUs                = 50 * 1000;
constexpr std::size_t MaximumWords   = 512;
constexpr std::size_t MaximumPath    = 200;
constexpr std::size_t DescriptionMax = 6 * 1024;

std::string addressText(std::uint32_t address)
{
    char text[16] = {};
    std::snprintf(text, sizeof(text), "%u.%u.%u.%u", static_cast<unsigned>(address >> 24U & 0xFFU),
                  static_cast<unsigned>(address >> 16U & 0xFFU), static_cast<unsigned>(address >> 8U & 0xFFU),
                  static_cast<unsigned>(address & 0xFFU));
    return text;
}

sockaddr_in targetOf(std::uint32_t address, std::uint16_t port)
{
    sockaddr_in target     = {};
    target.sin_family      = AF_INET;
    target.sin_port        = htons(port);
    target.sin_addr.s_addr = htonl(address);
    return target;
}

class Socket {
public:
    Socket(int type, const std::atomic<bool>& cancelled) : _handle(::socket(AF_INET, type, 0)), _cancelled(cancelled)
    {
        if (_handle >= 0) {
            ::fcntl(_handle, F_SETFL, ::fcntl(_handle, F_GETFL, 0) | O_NONBLOCK);
        }
    }
    ~Socket()
    {
        if (_handle >= 0) {
            ::close(_handle);
        }
    }
    Socket(const Socket&)            = delete;
    Socket& operator=(const Socket&) = delete;

    int handle() const
    {
        return _handle;
    }

    // False at the end of the time or when cancelled.
    bool wait(bool writable, Clock::time_point end) const
    {
        while (_handle >= 0 && !_cancelled && Clock::now() < end) {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(_handle, &set);
            timeval step = {};
            step.tv_usec = StepUs;
            const int result =
                ::select(_handle + 1, writable ? nullptr : &set, writable ? &set : nullptr, nullptr, &step);
            if (result != 0) {
                return result > 0;
            }
        }
        return false;
    }

    bool connect(std::uint32_t address, std::uint16_t port) const
    {
        const sockaddr_in target = targetOf(address, port);
        if (_handle < 0) {
            return false;
        }
        if (::connect(_handle, reinterpret_cast<const sockaddr*>(&target), sizeof(target)) == 0) {
            return true;
        }
        int error        = 0;
        socklen_t length = sizeof(error);
        return errno == EINPROGRESS && wait(true, Clock::now() + ConnectTime) &&
               ::getsockopt(_handle, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && error == 0;
    }

    bool send(const std::string& text) const
    {
        std::size_t sent = 0;
        const auto end   = Clock::now() + AnswerTime;
        while (sent < text.size()) {
            if (!wait(true, end)) {
                return false;
            }
            const auto count = ::send(_handle, text.data() + sent, text.size() - sent, 0);
            if (count < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                return false;
            }
            sent += static_cast<std::size_t>(std::max<decltype(count)>(count, 0));
        }
        return true;
    }

    std::string receive(milliseconds first, std::size_t maximum) const
    {
        std::string text;
        std::array<char, 512> part{};
        const auto longest = Clock::now() + LongestAnswer;
        while (text.size() < maximum &&
               wait(false, std::min(longest, Clock::now() + (text.empty() ? first : QuietTime)))) {
            const auto count = ::recv(_handle, part.data(), std::min(part.size(), maximum - text.size()), 0);
            if (count <= 0) {
                break;
            }
            text.append(part.data(), static_cast<std::size_t>(count));
        }
        return text;
    }

private:
    int _handle;
    const std::atomic<bool>& _cancelled;
};

std::string pageRequest(const std::string& host, const std::string& path)
{
    return "GET " + path + " HTTP/1.0\r\nHost: " + host +
           "\r\nUser-Agent: Capitano\r\nAccept: */*\r\nConnection: close\r\n\r\n";
}

int sendTls(void* context, const unsigned char* data, std::size_t size)
{
    const auto count = ::send(static_cast<const Socket*>(context)->handle(), data, size, 0);
    if (count >= 0) {
        return static_cast<int>(count);
    }
    return errno == EAGAIN || errno == EWOULDBLOCK ? MBEDTLS_ERR_SSL_WANT_WRITE : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

int receiveTls(void* context, unsigned char* data, std::size_t size)
{
    const auto count = ::recv(static_cast<const Socket*>(context)->handle(), data, size, 0);
    if (count >= 0) {
        return static_cast<int>(count);
    }
    return errno == EAGAIN || errno == EWOULDBLOCK ? MBEDTLS_ERR_SSL_WANT_READ : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

// The certificate is only read: devices at home sign their own, and nothing private is sent.
class SecureTalk {
public:
    explicit SecureTalk(Socket& socket) : _socket(socket)
    {
        mbedtls_ssl_init(&_ssl);
        mbedtls_ssl_config_init(&_config);
        mbedtls_entropy_init(&_entropy);
        mbedtls_ctr_drbg_init(&_random);
    }
    ~SecureTalk()
    {
        mbedtls_ssl_free(&_ssl);
        mbedtls_ssl_config_free(&_config);
        mbedtls_ctr_drbg_free(&_random);
        mbedtls_entropy_free(&_entropy);
    }
    SecureTalk(const SecureTalk&)            = delete;
    SecureTalk& operator=(const SecureTalk&) = delete;

    bool start()
    {
        if (mbedtls_ctr_drbg_seed(&_random, mbedtls_entropy_func, &_entropy, nullptr, 0) != 0 ||
            mbedtls_ssl_config_defaults(&_config, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                        MBEDTLS_SSL_PRESET_DEFAULT) != 0) {
            return false;
        }
        mbedtls_ssl_conf_authmode(&_config, MBEDTLS_SSL_VERIFY_NONE);
        mbedtls_ssl_conf_rng(&_config, mbedtls_ctr_drbg_random, &_random);
        if (mbedtls_ssl_setup(&_ssl, &_config) != 0 || mbedtls_ssl_set_hostname(&_ssl, nullptr) != 0) {
            return false;
        }
        mbedtls_ssl_set_bio(&_ssl, &_socket, sendTls, receiveTls, nullptr);
        const auto end = Clock::now() + HandshakeTime;
        for (;;) {
            const int result = mbedtls_ssl_handshake(&_ssl);
            if (result == 0) {
                return true;
            }
            if (!again(result, end)) {
                return false;
            }
        }
    }

    std::string certificate() const
    {
        const mbedtls_x509_crt* found = mbedtls_ssl_get_peer_cert(&_ssl);
        std::array<char, 256> text{};
        return found != nullptr && mbedtls_x509_dn_gets(text.data(), text.size(), &found->subject) > 0 ? text.data()
                                                                                                       : "";
    }

    std::string exchange(const std::string& request)
    {
        const auto end   = Clock::now() + AnswerTime;
        std::size_t sent = 0;
        while (sent < request.size()) {
            const int count = mbedtls_ssl_write(&_ssl, reinterpret_cast<const unsigned char*>(request.data()) + sent,
                                                request.size() - sent);
            if (count > 0) {
                sent += static_cast<std::size_t>(count);
            } else if (!again(count, end)) {
                return "";
            }
        }
        std::string text;
        std::array<unsigned char, 512> part{};
        auto quiet         = end;
        const auto longest = Clock::now() + LongestAnswer;
        while (text.size() < service_talk::MaximumText && Clock::now() < longest) {
            const int count =
                mbedtls_ssl_read(&_ssl, part.data(), std::min(part.size(), service_talk::MaximumText - text.size()));
            if (count > 0) {
                text.append(reinterpret_cast<const char*>(part.data()), static_cast<std::size_t>(count));
                quiet = Clock::now() + QuietTime;
            } else if (!again(count, quiet)) {
                break;
            }
        }
        return text;
    }

private:
    bool again(int result, Clock::time_point end) const
    {
        return (result == MBEDTLS_ERR_SSL_WANT_READ || result == MBEDTLS_ERR_SSL_WANT_WRITE) &&
               _socket.wait(result == MBEDTLS_ERR_SSL_WANT_WRITE, end);
    }

    Socket& _socket;
    mbedtls_ssl_context _ssl{};
    mbedtls_ssl_config _config{};
    mbedtls_entropy_context _entropy{};
    mbedtls_ctr_drbg_context _random{};
};

void askSecurely(Socket& socket, const std::string& host, ServiceAnswer& answer)
{
    // Too big for the stack of a task.
    const auto talk = std::make_unique<SecureTalk>(socket);
    if (talk->start()) {
        answer.certificate = talk->certificate();
        answer.text        = talk->exchange(pageRequest(host, "/"));
    }
}

std::string askUpnp(std::uint32_t address, const std::string& host, std::uint16_t port,
                    const std::atomic<bool>& cancelled)
{
    std::string text;
    {
        const Socket socket(SOCK_DGRAM, cancelled);
        if (socket.handle() < 0) {
            return "";
        }
        const std::string request =
            "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\n"
            "ST: upnp:rootdevice\r\n\r\n";
        // Some answer only to the group address, others only to their own.
        for (const std::uint32_t destination : {address, std::uint32_t{0xEFFFFFFA}}) {
            const sockaddr_in target = targetOf(destination, port);
            ::sendto(socket.handle(), request.data(), request.size(), 0, reinterpret_cast<const sockaddr*>(&target),
                     sizeof(target));
        }
        const auto end = Clock::now() + milliseconds(2500);
        std::array<char, 1024> packet{};
        while (text.empty() && socket.wait(false, end)) {
            sockaddr_in source = {};
            socklen_t length   = sizeof(source);
            const auto count   = ::recvfrom(socket.handle(), packet.data(), packet.size(), 0,
                                            reinterpret_cast<sockaddr*>(&source), &length);
            // The others of the network answer too.
            if (count > 0 && ntohl(source.sin_addr.s_addr) == address) {
                text.assign(packet.data(), static_cast<std::size_t>(count));
            }
        }
    }
    std::uint16_t page_port = 0;
    std::string path;
    if (service_talk::parseLocation(text, host, page_port, path)) {
        const Socket socket(SOCK_STREAM, cancelled);
        if (socket.connect(address, page_port) &&
            socket.send(pageRequest(host + ":" + std::to_string(page_port), path))) {
            text += socket.receive(AnswerTime, DescriptionMax);
        }
    }
    return text;
}

}  // namespace

namespace service_talk {

bool parseLocation(const std::string& answer, const std::string& address, std::uint16_t& port, std::string& path)
{
    constexpr char Name[] = "\nlocation:";
    const auto found =
        std::search(answer.begin(), answer.end(), Name, Name + sizeof(Name) - 1,
                    [](char left, char right) { return (left >= 'A' && left <= 'Z' ? left + 32 : left) == right; });
    if (found == answer.end()) {
        return false;
    }
    const std::size_t begin =
        answer.find_first_not_of(" \t", static_cast<std::size_t>(found - answer.begin()) + sizeof(Name) - 1);
    if (begin == std::string::npos) {
        return false;
    }
    const std::string link   = answer.substr(begin, answer.find_first_of(" \t\r\n", begin) - begin);
    const std::string prefix = "http://" + address;
    if (link.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    std::size_t at = prefix.size();
    port           = 80;
    if (at < link.size() && link[at] == ':') {
        char* end         = nullptr;
        const long number = std::strtol(link.c_str() + at + 1, &end, 10);
        at                = static_cast<std::size_t>(end - link.c_str());
        if (number <= 0 || number > 65535) {
            return false;
        }
        port = static_cast<std::uint16_t>(number);
    }
    path = at < link.size() ? link.substr(at) : "/";
    return path.front() == '/' && path.size() <= MaximumPath;
}

ServiceAnswer ask(std::uint32_t address, const ServiceRequest& request, const std::atomic<bool>& cancelled)
{
    ServiceAnswer answer;
    answer.port            = request.port;
    answer.question        = request.question;
    const std::string host = addressText(address);
    if (request.question == ServiceQuestion::Upnp) {
        answer.text = askUpnp(address, host, request.port, cancelled);
        return answer;
    }
    Socket socket(SOCK_STREAM, cancelled);
    if (!socket.connect(address, request.port)) {
        return answer;
    }
    switch (request.question) {
        case ServiceQuestion::SecureWeb:
            askSecurely(socket, host, answer);
            break;
        case ServiceQuestion::Web:
            if (socket.send(pageRequest(host, "/"))) {
                answer.text = socket.receive(AnswerTime, MaximumText);
            }
            break;
        case ServiceQuestion::Rtsp:
            if (socket.send("OPTIONS * RTSP/1.0\r\nCSeq: 1\r\nUser-Agent: Capitano\r\n\r\n")) {
                answer.text = socket.receive(AnswerTime, MaximumWords);
            }
            break;
        default:
            answer.text = socket.receive(FirstWordsTime, MaximumWords);
            break;
    }
    return answer;
}

}  // namespace service_talk
