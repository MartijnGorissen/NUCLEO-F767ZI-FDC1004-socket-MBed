#include "mbed.h"
#include "fdc1004.h"
#include "tcp_client.h"
#include "EthernetInterface.h"


#define IP_STM "192.168.2.101"      // Elke STM heeft een ander ip nodig, dus 192.168.2.xxx
#define IP_MASK "255.255.255.0"
#define IP_PI "192.168.2.100"

BufferedSerial pc(USBTX, USBRX, 115200);

// I2C pinnen voor NUCLEO-F767ZI
I2C i2c(PB_9, PB_8); //SDA, SCL

//static ip STM
EthernetInterface net;

void print(const char *msg)
{
    pc.write(msg, strlen(msg));
}

int main()
{
    int ack_fail_count = 0;
    const int ACK_FAIL_LIMIT = 3;

    print("Start Mbed FDC1004 + TCP client\r\n");

    // I2C snelheid
    i2c.frequency(100000);

    // FDC1004 class, CAPDAC = 3 → ~9.375 pF offset
    FDC1004 fdc(i2c, 3);

    if (!fdc.init()) {
        print("FDC1004 init failed\r\n");
    } else {
        char buf[64];
        std::snprintf(buf, sizeof(buf),
                      "FDC1004 DeviceID=0x%04X, ManID=0x%04X\r\n",
                      fdc.device_id(), fdc.manufacturer_id());
        print(buf);
    }



    // static ip
     nsapi_error_t err = net.set_network(
        IP_STM,
        IP_MASK,
        IP_PI
    );
    if (err != NSAPI_ERROR_OK) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "set_network failed: %d\r\n", err);
        print(buf);
        while (true) { ThisThread::sleep_for(1s); }
    }

    err = net.connect();
    if (err != NSAPI_ERROR_OK) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "Network connect failed: %d\r\n", err);
        print(buf);
        while (true) { ThisThread::sleep_for(1s); }
    }

    SocketAddress addr;
    nsapi_error_t ip_err = net.get_ip_address(&addr);
    if (ip_err == NSAPI_ERROR_OK) {
        char ipbuf[64];
        std::snprintf(ipbuf, sizeof(ipbuf),
                    "Network up. IP: %s\r\n",
                    addr.get_ip_address());
        print(ipbuf);
    } else {
        print("Failed to get IP address\r\n");
    }

    // TCP client naar de Pi 
    TcpClient client(&net, IP_PI, 5000);

    while (true) {
        if (!client.is_connected()) {
            print("Connecting to server...\r\n");
            nsapi_error_t c_err = client.connect();
            if (c_err != NSAPI_ERROR_OK) {
                char buf[64];
                std::snprintf(buf, sizeof(buf),
                              "TCP connect failed: %d\r\n", c_err);
                print(buf);
                ThisThread::sleep_for(5s);
                continue;
            }
            print("TCP connected\r\n");
        }

        // Meting uitvoeren
        double c_pf;
        if (!fdc.read_pf(c_pf)) {
            print("Error reading FDC1004\r\n");
        } else {
            char line[64];
            std::snprintf(line, sizeof(line), "IP=%s;C=%.4f", IP_STM, c_pf);
            print(line);
            print("\r\n");


            // Naar Pi sturen
            nsapi_error_t send_err = client.send_line(line);
            if (send_err != NSAPI_ERROR_OK) {
                char buf[64];
                std::snprintf(buf, sizeof(buf),
                              "Send failed: %d, closing socket\r\n", send_err);
                print(buf);
                client.close();
            } else {
                char buf[64];
                std::snprintf(buf, sizeof(buf),
                              "Sent: %s\r\n", line);
                print(buf);
            }
        }
        nsapi_error_t ack_err = client.wait_for_ack(1000);
        if (ack_err == NSAPI_ERROR_OK) {
            ack_fail_count = 0; // alles goed
        } else {
            ack_fail_count++;
            char buf[64];
            std::snprintf(buf, sizeof(buf),
                        "ACK failed (%d): %d\r\n", ack_fail_count, ack_err);
            print(buf);

            if (ack_fail_count >= ACK_FAIL_LIMIT) {
                print("Too many ACK failures, reconnecting...\r\n");
                client.close();
            }
        }

        // elke paar seconden
        ThisThread::sleep_for(2s);
    }
}
