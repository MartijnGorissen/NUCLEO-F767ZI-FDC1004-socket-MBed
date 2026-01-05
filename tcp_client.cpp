// tcp_client.cpp
#include "tcp_client.h"
#include <string>

TcpClient::TcpClient(NetworkInterface *net, const char *host, uint16_t port)
    : _net(net),
      _host(host),
      _port(port),
      _socket(),
      _connected(false)
{
}

nsapi_error_t TcpClient::connect()
{
    if (!_net) {
        return NSAPI_ERROR_NO_CONNECTION;
    }

    if (_connected) {
        _socket.close();
        _connected = false;
    }

    nsapi_error_t err = _socket.open(_net);
    if (err != NSAPI_ERROR_OK) {
        return err;
    }

    SocketAddress addr;
    err = _net->gethostbyname(_host, &addr);
    if (err != NSAPI_ERROR_OK) {
        _socket.close();
        return err;
    }

    addr.set_port(_port);

    err = _socket.connect(addr);
    if (err == NSAPI_ERROR_OK) {
        _connected = true;
    } else {
        _socket.close();
    }
    return err;
}

void TcpClient::close()
{
    if (_connected) {
        _socket.close();
        _connected = false;
    }
}

nsapi_error_t TcpClient::send_line(const char *line)
{
    if (!_connected) {
        return NSAPI_ERROR_NO_CONNECTION;
    }

    // We sturen "line + \r\n"
    std::string s(line);
    s += "\r\n";

    const char *data = s.c_str();
    nsapi_size_t len = s.size();
    nsapi_size_t sent = 0;

    while (sent < len) {
        nsapi_size_or_error_t ret = _socket.send(data + sent, len - sent);
        if (ret < 0) {
            _connected = false;
            _socket.close();
            return ret;
        }
        sent += ret;
    }

    return NSAPI_ERROR_OK;
}

nsapi_error_t TcpClient::wait_for_ack(int timeout_ms)
{
    if (!_connected) {
        return NSAPI_ERROR_NO_CONNECTION;
    }

    _socket.set_timeout(timeout_ms);  // ms

    char buf[16];
    int idx = 0;

    while (idx < (int)sizeof(buf) - 1) {
        nsapi_size_or_error_t ret = _socket.recv(&buf[idx], 1);
        if (ret == 0) {
            // Verbinding netjes gesloten door server
            _connected = false;
            _socket.close();
            return NSAPI_ERROR_NO_CONNECTION;
        }
        if (ret < 0) {
            // Timeout of andere fout
            // bijvoorbeeld NSAPI_ERROR_WOULD_BLOCK of NSAPI_ERROR_CONNECTION_LOST
            return ret;
        }

        if (buf[idx] == '\n') {
            buf[idx] = '\0';
            break;
        }
        idx++;
    }

    buf[idx] = '\0';

    // Verwacht "ACK"
    if (strncmp(buf, "ACK", 3) == 0) {
        return NSAPI_ERROR_OK;
    } else {
        // Onverwachte reply, maar verbinding leeft nog
        return NSAPI_ERROR_NO_ADDRESS; // of een andere code die je zelf kiest
    }
}
