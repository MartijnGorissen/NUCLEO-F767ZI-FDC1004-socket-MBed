// tcp_client.h
#pragma once

#include "mbed.h"

class TcpClient {
public:
    TcpClient(NetworkInterface *net, const char *host, uint16_t port);

    // Maakt (opnieuw) verbinding
    nsapi_error_t connect();

    // Verbreekt verbinding
    void close();

    // Stuurt een complete regel (zonder \r\n toevoegen)
    nsapi_error_t send_line(const char *line);

    // Wacht op een ACK-regel ("ACK\n"). timeout_ms = -1 => blokkerend
    nsapi_error_t wait_for_ack(int timeout_ms = 1000);


    bool is_connected() const { return _connected; }

private:
    NetworkInterface *_net;
    const char *_host;
    uint16_t _port;
    TCPSocket _socket;
    bool _connected;
};
