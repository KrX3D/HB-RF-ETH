// Host unit test for the packet buffers of the CCU connection (src/rawuartudplistener.cpp).
// Runs the real listener against minimal fakes of lwIP, FreeRTOS and ESP-IDF; run.sh provides
// empty headers in their place.
// Build and run: test/host/run.sh
#include <arpa/inet.h>
#include <assert.h>
#include <atomic>
#include <deque>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <vector>

typedef std::vector<unsigned char> bytes;

// --- ESP-IDF ---
#define ESP_LOGE(tag, ...) ((void)(tag), (void)snprintf(NULL, 0, __VA_ARGS__))
typedef int gpio_num_t;
typedef int ledc_channel_config_t;
static int64_t now = 100000000;
static int64_t esp_timer_get_time() { return now; }

// --- lwIP ---
struct ip4_addr_t { uint32_t addr; };
struct ip_addr_t { union { ip4_addr_t ip4; } u_addr; uint8_t type; };
struct pbuf { pbuf *next; void *payload; uint16_t len; };
struct udp_pcb {};
struct tcpip_api_call_data {};
typedef int err_t;
typedef uint16_t u16_t;
typedef void (*udp_recv_fn)(void *, udp_pcb *, pbuf *, const ip_addr_t *, uint16_t);
enum { IPADDR_TYPE_V4 = 0, PBUF_TRANSPORT, PBUF_RAM };
#define ip_2_ip4(ipaddr) (&(ipaddr)->u_addr.ip4)
static const ip_addr_t anyAddress = {};
#define IP4_ADDR_ANY (&anyAddress)

static int openBuffers = 0;    // allocated and not freed yet
static std::vector<bytes> sent; // packets sent to the CCU

static pbuf *pbuf_alloc(int, uint16_t len, int)
{
    openBuffers++;
    return new pbuf{NULL, new unsigned char[len], len};
}
static void pbuf_free(pbuf *pb)
{
    openBuffers--;
    delete[] (unsigned char *)pb->payload;
    delete pb;
}
static udp_pcb *udp_new() { static udp_pcb pcb; return &pcb; }
static void udp_recv(udp_pcb *, udp_recv_fn, void *) {}
static void udp_remove(udp_pcb *) {}
static void udp_disconnect(udp_pcb *) {}
static err_t udp_bind(udp_pcb *, const ip_addr_t *, uint16_t) { return 0; }
static err_t udp_sendto(udp_pcb *, pbuf *pb, const ip_addr_t *, uint16_t)
{
    unsigned char *data = (unsigned char *)pb->payload;
    sent.push_back(bytes(data, data + pb->len));
    return 0;
}
static err_t tcpip_api_call(err_t (*fn)(tcpip_api_call_data *), tcpip_api_call_data *call) { return fn(call); }

// --- FreeRTOS ---
typedef void *QueueHandle_t;
typedef void *TaskHandle_t;
typedef uint32_t TickType_t;
enum { portTICK_PERIOD_MS = 1, portMAX_DELAY = 0x7fffffff, pdTRUE = 1, pdFALSE = 0, pdPASS = 1 };
struct QueueEmpty {};
static std::deque<void *> queue; // NULL: nothing received within the wait time

static QueueHandle_t xQueueCreate(int, int) { return NULL; }
static const size_t QUEUE_LENGTH = 32;
static int xQueueSend(QueueHandle_t, void *item, int wait)
{
    // Called by the lwIP thread. The reader of the queue needs that thread to send, so waiting would block both forever.
    assert(wait == 0);
    if (queue.size() >= QUEUE_LENGTH)
        return pdFALSE;
    queue.push_back(*(void **)item);
    return pdPASS;
}
static int xQueueReceive(QueueHandle_t, void *item, TickType_t)
{
    if (queue.empty())
        throw QueueEmpty(); // leaves the endless loop of the task
    void *event = queue.front();
    queue.pop_front();
    if (!event)
        return pdFALSE;
    *(void **)item = event;
    return pdTRUE;
}
static void xTaskCreate(void (*)(void *), const char *, int, void *, int, TaskHandle_t *) {}
static void vTaskDelete(TaskHandle_t) {}

#include "../../src/rawuartudplistener.cpp"

// --- Radio module ---
RadioModuleConnector::RadioModuleConnector(LED *, LED *, LED *) {}
void RadioModuleConnector::setLED(bool, bool, bool) {}
void RadioModuleConnector::setFrameHandler(FrameHandler *, bool) {}
void RadioModuleConnector::resetModule() {}
void RadioModuleConnector::sendFrame(unsigned char *, uint16_t) {}

static void run(RawUartUdpListener &listener)
{
    try
    {
        listener._udpQueueHandler();
    }
    catch (QueueEmpty &)
    {
    }
}

// Lets the listener handle a packet from the CCU; the CRC is added here
static void receive(RawUartUdpListener &listener, bytes packet)
{
    uint16_t crc = HMFrame::crc(packet.data(), packet.size());
    packet.push_back(crc >> 8);
    packet.push_back(crc & 0xff);

    udp_event_t *event = (udp_event_t *)malloc(sizeof(udp_event_t));
    event->pb = pbuf_alloc(PBUF_TRANSPORT, packet.size(), PBUF_RAM);
    memcpy(event->pb->payload, packet.data(), packet.size());
    event->addr.addr = 0x0a00000a;
    event->port = 40000;
    queue.push_back(event);
    run(listener);
}

// Returns how many packets the listener sent to the CCU for one radio frame
static size_t radioFrame(RawUartUdpListener &listener)
{
    unsigned char frame[] = {0xfd, 0, 1, 2};
    size_t before = sent.size();
    listener.handleFrame(frame, sizeof(frame));
    return sent.size() - before;
}

int main()
{
    RadioModuleConnector radioModule(NULL, NULL, NULL);
    RawUartUdpListener listener(&radioModule);
    listener.start();

    receive(listener, {0, 1, 2, 0}); // connect, protocol version 2
    unsigned char identifier = sent.at(0).at(4);
    receive(listener, {5, 2}); // start connection
    assert(radioFrame(listener) == 1);
    assert(openBuffers == 0);

    // The CCU goes away
    now += 5000001;
    queue.push_back(NULL);
    run(listener);
    assert(listener.getConnectedRemoteAddress().addr == 0);
    assert(openBuffers == 0); // the keepalive that is due in the same pass

    for (int i = 0; i < 100; i++)
        assert(radioFrame(listener) == 0);
    assert(openBuffers == 0);

    // The CCU resumes with its identifier and does not send "start connection" again
    receive(listener, {0, 3, 2, identifier});
    assert(radioFrame(listener) == 1);
    assert(openBuffers == 0);

    // A burst of packets is dropped when the queue is full, it neither waits nor leaks
    int accepted = 0;
    for (int i = 0; i < 100; i++)
    {
        unsigned char payload[4] = {};
        pbuf pb = {NULL, payload, sizeof(payload)};
        ip_addr_t sender = {};
        sender.u_addr.ip4.addr = 0x0a00000b;
        size_t queued = queue.size();
        bool taken = listener._udpReceivePacket(&pb, &sender, 40001);
        assert(taken == (queue.size() == queued + 1));
        if (taken)
        {
            udp_event_t *event = (udp_event_t *)queue.back();
            assert(event->pb == &pb && event->addr.addr == 0x0a00000b && event->port == 40001);
            free(event);
            queue.back() = NULL;
            accepted++;
        }
    }
    assert(accepted == (int)QUEUE_LENGTH);
    queue.clear();

    printf("CCU packet buffer tests passed\n");
    return 0;
}
