/* 
 *  rawuartudplistener.cpp is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
 *  
 *  Copyright 2022 Alexander Reinert
 *  
 *  The HB-RF-ETH firmware is licensed under a
 *  Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License.
 *  
 *  You should have received a copy of the license along with this
 *  work.  If not, see <http://creativecommons.org/licenses/by-nc-sa/4.0/>.
 *  
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *  
 */

#include "rawuartudplistener.h"
#include "hmframe.h"
#include "esp_log.h"
#include "udphelper.h"

static const char *TAG = "RawUartUdpListener";

void _raw_uart_udpQueueHandlerTask(void *parameter)
{
    ((RawUartUdpListener *)parameter)->_udpQueueHandler();
}

void _raw_uart_udpReceivePaket(void *arg, udp_pcb *pcb, pbuf *pb, const ip_addr_t *addr, uint16_t port)
{
    while (pb != NULL)
    {
        pbuf *this_pb = pb;
        pb = pb->next;
        this_pb->next = NULL;
        if (!((RawUartUdpListener *)arg)->_udpReceivePacket(this_pb, addr, port))
        {
            pbuf_free(this_pb);
        }
    }
}

RawUartUdpListener::RawUartUdpListener(RadioModuleConnector *radioModuleConnector) : _radioModuleConnector(radioModuleConnector), _connection(this)
{
}

bool RawUartUdpListener::isCcuRestartRequired()
{
    return _connection.isCcuRestartRequired();
}

void RawUartUdpListener::setLED(bool red, bool green, bool blue)
{
    _radioModuleConnector->setLED(red, green, blue);
}

void RawUartUdpListener::resetModule()
{
    _radioModuleConnector->resetModule();
}

void RawUartUdpListener::sendToRadioModule(unsigned char *buffer, uint16_t len)
{
    _radioModuleConnector->sendFrame(buffer, len);
}

void RawUartUdpListener::handlePacket(pbuf *pb, ip4_addr_t addr, uint16_t port)
{
    static const char *const typeNames[] = {"connect", "disconnect", "keepalive", "LED", "reset", "startconn", "endconn", "frame"};

    size_t length = pb->len;
    unsigned char *data = (unsigned char *)(pb->payload);

    int64_t now = esp_timer_get_time();
    raw_uart_result_t result = _connection.handlePacket(data, length, addr.addr, port, now);

    // RAW_UART_RECONNECT_REJECTED is already limited by the connection
    if (result != RAW_UART_OK && result != RAW_UART_RECONNECT_REJECTED && !_logLimiter.allow(now))
        return;

    switch (result)
    {
    case RAW_UART_OK:
    case RAW_UART_RECONNECT_REJECTED_AGAIN:
        break;

    case RAW_UART_TOO_SHORT:
        ESP_LOGE(TAG, "Received invalid raw-uart packet, length %d", length);
        break;

    case RAW_UART_WRONG_SENDER:
        ESP_LOGE(TAG, "Received raw-uart packet from invalid address.");
        break;

    case RAW_UART_BAD_CRC:
        ESP_LOGE(TAG, "Received raw-uart packet with invalid crc.");
        break;

    case RAW_UART_BAD_LENGTH: // only returned for known types
        ESP_LOGE(TAG, "Received invalid raw-uart %s packet, length %d", typeNames[data[0]], length);
        break;

    case RAW_UART_UNKNOWN_TYPE:
        ESP_LOGE(TAG, "Received invalid raw-uart packet with unknown type %d", data[0]);
        break;

    case RAW_UART_RECONNECT_REJECTED:
        ESP_LOGE(TAG, "Received raw-uart reconnect packet with invalid endpoint identifier %d, should be %d. The CCU software has to be restarted.", data[3], _connection.endpointIdentifier());
        break;
    }
}

ip4_addr_t RawUartUdpListener::getConnectedRemoteAddress()
{
    uint16_t port = _connection.remotePort();
    uint32_t address = _connection.remoteAddress();

    if (port)
    {
        ip4_addr_t res{ .addr = address };
        return res;
    }
    else
    {
        return IP4_ADDR_ANY->u_addr.ip4;
    }
}

void RawUartUdpListener::sendMessage(unsigned char command, unsigned char *buffer, size_t len)
{
    uint16_t port = _connection.remotePort();
    uint32_t address = _connection.remoteAddress();

    if (!port)
        return;

    pbuf *pb = pbuf_alloc(PBUF_TRANSPORT, len + RAW_UART_OVERHEAD, PBUF_RAM);
    unsigned char *sendBuffer = (unsigned char *)pb->payload;

    ip_addr_t addr;
    addr.type = IPADDR_TYPE_V4;
    addr.u_addr.ip4.addr = address;

    _connection.buildPacket(sendBuffer, command, buffer, len);

    _udp_sendto(_pcb, pb, &addr, port);
    pbuf_free(pb);
}

void RawUartUdpListener::handleFrame(unsigned char *buffer, uint16_t len)
{
    if (!_connection.handleRadioFrame(buffer, len))
        ESP_LOGE(TAG, "Received oversized frame from radio module, length %d", len);
}

void RawUartUdpListener::start()
{
    _udp_queue = xQueueCreate(32, sizeof(udp_event_t *));
    xTaskCreate(_raw_uart_udpQueueHandlerTask, "RawUartUdpListener_UDP_QueueHandler", 4096, this, 15, &_tHandle);

    _pcb = udp_new();
    udp_recv(_pcb, &_raw_uart_udpReceivePaket, (void *)this);

    _udp_bind(_pcb, IP4_ADDR_ANY, 3008);

    _radioModuleConnector->setFrameHandler(this, false);
}

void RawUartUdpListener::stop()
{
    _udp_disconnect(_pcb);
    udp_recv(_pcb, NULL, NULL);
    _udp_remove(_pcb);
    _pcb = NULL;

    _radioModuleConnector->setFrameHandler(NULL, false);
    vTaskDelete(_tHandle);
}

void RawUartUdpListener::_udpQueueHandler()
{
    udp_event_t *event = NULL;

    for (;;)
    {
        if (xQueueReceive(_udp_queue, &event, (portTickType)(100 / portTICK_PERIOD_MS)) == pdTRUE)
        {
            handlePacket(event->pb, event->addr, event->port);
            pbuf_free(event->pb);
            free(event);
        }

        if (_connection.tick(esp_timer_get_time()))
            ESP_LOGE(TAG, "Connection timed out");
    }

    vTaskDelete(NULL);
}

bool RawUartUdpListener::_udpReceivePacket(pbuf *pb, const ip_addr_t *addr, uint16_t port)
{
    udp_event_t *e = (udp_event_t *)malloc(sizeof(udp_event_t));
    if (!e)
    {
        return false;
    }

    e->pb = pb;

    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wpointer-arith"

    ip_hdr *iphdr = reinterpret_cast<ip_hdr *>(pb->payload - UDP_HLEN - IP_HLEN);
    e->addr.addr = iphdr->src.addr;

    udp_hdr *udphdr = reinterpret_cast<udp_hdr *>(pb->payload - UDP_HLEN);
    e->port = ntohs(udphdr->src);

    #pragma GCC diagnostic pop

    // Never wait here: this is the lwIP thread, and the task that empties the queue needs it to send.
    // Waiting for a full queue would block both forever, and with them the whole network.
    if (xQueueSend(_udp_queue, &e, 0) != pdPASS)
    {
        free((void *)(e));
        return false;
    }
    return true;
}
