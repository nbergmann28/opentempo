#include "TimeApi.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <zephyr/data/json.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/http/client.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>

LOG_MODULE_REGISTER(time_api, LOG_LEVEL_INF);

namespace net
{
    namespace
    {
        constexpr const char * kHost = "timeapi.io";
        constexpr const char * kPort = "443";
        constexpr const char * kUrl =
            "/api/v1/time/current/zone?timezone=" CONFIG_OPENTEMPO_TIMEZONE;
        constexpr int32_t kTimeoutMs = 10000;

        // Both roots validate the current chain. The second is a fallback in case the server stops
        // sending the cross-signed certificate.
        constexpr sec_tag_t kUserTrustTag = 1;
        constexpr sec_tag_t kSectigoTag = 2;

        constexpr uint8_t kUserTrustRoot[] = {
#include "UserTrustRsa.der.inc"
        };
        constexpr uint8_t kSectigoRoot[] = {
#include "SectigoRootR46.der.inc"
        };

        struct ResponseBody
        {
            std::array<char, 384> data = {};
            size_t length = 0;
        };

        struct TimeResponse
        {
            const char * time;
        };

        class Socket
        {
          public:
            explicit Socket(int descriptor) : descriptor(descriptor)
            {
            }
            ~Socket()
            {
                if (descriptor >= 0)
                {
                    zsock_close(descriptor);
                }
            }
            Socket(const Socket &) = delete;
            Socket & operator=(const Socket &) = delete;

            int Get() const
            {
                return descriptor;
            }

          private:
            int descriptor;
        };

        bool AddRootCertificates()
        {
            const int userTrust = tls_credential_add(kUserTrustTag, TLS_CREDENTIAL_CA_CERTIFICATE,
                                                     kUserTrustRoot, sizeof(kUserTrustRoot));
            const int sectigo = tls_credential_add(kSectigoTag, TLS_CREDENTIAL_CA_CERTIFICATE,
                                                   kSectigoRoot, sizeof(kSectigoRoot));
            return (userTrust == 0 || userTrust == -EEXIST) && (sectigo == 0 || sectigo == -EEXIST);
        }

        bool Configure(int socket)
        {
            const std::array<sec_tag_t, 2> tags = {kUserTrustTag, kSectigoTag};
            const int verify = ZSOCK_TLS_PEER_VERIFY_REQUIRED;
            const zsock_timeval timeout = {.tv_sec = kTimeoutMs / 1000, .tv_usec = 0};

            return zsock_setsockopt(socket, ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST, tags.data(),
                                    sizeof(tags)) == 0 &&
                   zsock_setsockopt(socket, ZSOCK_SOL_TLS, ZSOCK_TLS_PEER_VERIFY, &verify,
                                    sizeof(verify)) == 0 &&
                   zsock_setsockopt(socket, ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME, kHost,
                                    strlen(kHost)) == 0 &&
                   zsock_setsockopt(socket, ZSOCK_SOL_SOCKET, ZSOCK_SO_RCVTIMEO, &timeout,
                                    sizeof(timeout)) == 0 &&
                   zsock_setsockopt(socket, ZSOCK_SOL_SOCKET, ZSOCK_SO_SNDTIMEO, &timeout,
                                    sizeof(timeout)) == 0;
        }

        // Called once per fragment, as the server uses chunked transfer encoding
        int OnResponse(http_response * response, http_final_call /*isFinal*/, void * userData)
        {
            auto * body = static_cast<ResponseBody *>(userData);
            if (response->body_frag_start == nullptr || response->body_frag_len == 0)
            {
                return 0;
            }
            // Keep one byte for the terminator
            if (response->body_frag_len >= body->data.size() - body->length)
            {
                return -EMSGSIZE;
            }
            std::copy_n(response->body_frag_start, response->body_frag_len,
                        body->data.begin() + body->length);
            body->length += response->body_frag_len;
            return 0;
        }

        std::optional<TimeOfDay> ParseTime(ResponseBody & body)
        {
            static const json_obj_descr descriptor[] = {
                JSON_OBJ_DESCR_PRIM(TimeResponse, time, JSON_TOK_STRING),
            };

            TimeResponse response = {};
            const int64_t fields = json_obj_parse(body.data.data(), body.length, descriptor,
                                                  ARRAY_SIZE(descriptor), &response);
            if (fields < 0 || response.time == nullptr)
            {
                return std::nullopt;
            }

            unsigned int hours = 0;
            unsigned int minutes = 0;
            unsigned int seconds = 0;
            if (sscanf(response.time, "%2u:%2u:%2u", &hours, &minutes, &seconds) != 3 ||
                hours > 23 || minutes > 59 || seconds > 59)
            {
                return std::nullopt;
            }
            return TimeOfDay{hours, minutes, seconds};
        }
    } // namespace

    std::optional<TimeOfDay> FetchTime()
    {
        if (!AddRootCertificates())
        {
            LOG_ERR("Failed to register root certificates");
            return std::nullopt;
        }

        zsock_addrinfo hints = {};
        hints.ai_family = NET_AF_INET;
        hints.ai_socktype = NET_SOCK_STREAM;
        zsock_addrinfo * address = nullptr;
        int ret = zsock_getaddrinfo(kHost, kPort, &hints, &address);
        if (ret != 0 || address == nullptr)
        {
            LOG_ERR("DNS lookup failed: %d", ret);
            return std::nullopt;
        }

        const Socket socket(
            zsock_socket(address->ai_family, address->ai_socktype, NET_IPPROTO_TLS_1_2));
        const bool isConnected =
            socket.Get() >= 0 && Configure(socket.Get()) &&
            zsock_connect(socket.Get(), address->ai_addr, address->ai_addrlen) == 0;
        const int connectError = errno;
        zsock_freeaddrinfo(address);
        if (!isConnected)
        {
            LOG_ERR("TLS connection failed: %d", connectError);
            return std::nullopt;
        }

        static std::array<uint8_t, 512> receiveBuffer;
        ResponseBody body;

        http_request request = {};
        request.method = HTTP_GET;
        request.url = kUrl;
        request.host = kHost;
        request.protocol = "HTTP/1.1";
        request.response = OnResponse;
        request.recv_buf = receiveBuffer.data();
        request.recv_buf_len = receiveBuffer.size();

        ret = http_client_req(socket.Get(), &request, kTimeoutMs, &body);
        if (ret < 0 || request.internal.response.http_status_code != 200)
        {
            LOG_ERR("Request failed: %d, HTTP status %u", ret,
                    request.internal.response.http_status_code);
            return std::nullopt;
        }

        const std::optional<TimeOfDay> time = ParseTime(body);
        if (!time.has_value())
        {
            LOG_ERR("Unexpected response");
        }
        return time;
    }
} // namespace net
