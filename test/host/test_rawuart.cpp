// Host unit test for the CCU connection (include/rawuartprotocol.h)
// Build and run: test/host/run.sh
#include <assert.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "rawuartprotocol.h"

typedef std::vector<unsigned char> bytes;

static const uint32_t CCU = 0x0a00000a, OTHER = 0x0a00000b;
static const uint16_t PORT = 40000;
static const int64_t SEC = 1000000;

// Records what the connection does. Like the firmware, it drops messages while no CCU is connected.
struct Board : RawUartActions
{
    RawUartConnection connection{this};
    std::string led;
    int resets = 0;
    std::vector<bytes> toModule, toCcu;
    int64_t now = 100 * SEC;

    void setLED(bool r, bool g, bool b) { led = std::string(r ? "R" : "") + (g ? "G" : "") + (b ? "B" : ""); }
    void resetModule() { resets++; }
    void sendToRadioModule(unsigned char *buffer, uint16_t len) { toModule.push_back(bytes(buffer, buffer + len)); }
    void sendMessage(unsigned char command, unsigned char *buffer, size_t len)
    {
        if (!connection.remotePort())
            return;
        bytes packet(len + RAW_UART_OVERHEAD);
        connection.buildPacket(packet.data(), command, buffer, len);
        toCcu.push_back(packet);
    }

    // packet without its CRC, which is added here
    raw_uart_result_t receive(bytes packet, uint32_t address = CCU, uint16_t port = PORT)
    {
        uint16_t crc = HMFrame::crc(packet.data(), packet.size());
        packet.push_back(crc >> 8);
        packet.push_back(crc & 0xff);
        return connection.handlePacket(packet.data(), packet.size(), address, port, now);
    }

    // payload of the only message sent since the last call
    bytes sent(unsigned char type)
    {
        assert(toCcu.size() == 1);
        bytes p = toCcu[0];
        toCcu.clear();
        assert(p[0] == type);
        uint16_t crc = HMFrame::crc(p.data(), p.size() - 2);
        assert(p[p.size() - 2] == crc >> 8 && p[p.size() - 1] == (crc & 0xff));
        return bytes(p.begin() + 2, p.end() - 2);
    }

    bool forwardsRadioFrames()
    {
        unsigned char frame[] = {0xfd, 1, 2};
        size_t before = toCcu.size();
        assert(connection.handleRadioFrame(frame, sizeof(frame)));
        bool forwarded = toCcu.size() > before;
        toCcu.resize(before);
        return forwarded;
    }

    // connects with protocol version 2 and starts the connection, returns the endpoint identifier
    unsigned char connect()
    {
        assert(receive({0, 1, 2, 0}) == RAW_UART_OK);
        unsigned char id = sent(0)[2];
        assert(receive({5, 2}) == RAW_UART_OK);
        assert(forwardsRadioFrames());
        return id;
    }
};

static void testPacketFormat()
{
    // CRCs calculated independently of HMFrame::crc
    Board b;
    unsigned char keepalive[] = {2, 0, 0x7f, 0x0d};
    unsigned char packet[4];
    b.connection.buildPacket(packet, 2, NULL, 0);
    assert(memcmp(packet, keepalive, 4) == 0);

    unsigned char connect[] = {0, 5, 1, 0x92, 0x2f};
    assert(b.connection.handlePacket(connect, sizeof(connect), CCU, PORT, b.now) == RAW_UART_OK);

    // the counter wraps after 255
    for (int i = 0; i < 254; i++)
        b.connection.buildPacket(packet, 2, NULL, 0);
    assert(packet[1] == 255); // the connect response used one number
    b.connection.buildPacket(packet, 2, NULL, 0);
    assert(packet[1] == 0);
}

static void testConnectV1()
{
    Board b;
    assert(b.connection.remotePort() == 0);
    assert(b.receive({0, 42, 1}) == RAW_UART_OK);
    assert(b.sent(0) == bytes({1, 42})); // protocol version and counter of the request
    assert(b.connection.remotePort() == PORT && b.connection.remoteAddress() == CCU);
    assert(b.led == "RG");
    assert(!b.forwardsRadioFrames()); // only after startconn
}

static void testConnectV2()
{
    Board b;
    assert(b.receive({0, 42, 2, 0}) == RAW_UART_OK);
    bytes response = b.sent(0);
    assert(response.size() == 3 && response[0] == 2 && response[1] == 42);
    assert(response[2] != 0); // 0 means "new session" in a request
    assert(b.connection.remotePort() == PORT && b.connection.remoteAddress() == CCU);
    assert(b.led == "RG");
    assert(!b.forwardsRadioFrames());

    // a new session gets another identifier and has to be started again
    b.receive({5, 1});
    assert(b.forwardsRadioFrames());
    b.receive({0, 43, 2, 0});
    assert(b.sent(0)[2] != response[2]);
    assert(!b.forwardsRadioFrames());

    // identifiers stay usable after the 8 bit overflow
    for (int i = 0; i < 300; i++)
    {
        b.receive({0, 1, 2, 0});
        unsigned char id = b.sent(0)[2];
        assert(id != 0);
        assert(b.receive({0, 1, 2, id}) == RAW_UART_OK);
        assert(b.sent(0)[2] == id);
    }
}

static void testTimeoutAndReconnect()
{
    Board b;
    unsigned char id = b.connect();

    b.now += 5 * SEC;
    assert(!b.connection.tick(b.now)); // exactly 5 s is still fine
    b.toCcu.clear();
    b.receive({2, 3}); // a keepalive extends the connection
    b.now += 5 * SEC;
    assert(!b.connection.tick(b.now));
    b.toCcu.clear();

    b.now += 1;
    assert(b.connection.tick(b.now));
    assert(b.connection.remotePort() == 0 && b.connection.remoteAddress() == 0);
    assert(b.led == "R");
    assert(!b.connection.tick(b.now + SEC)); // reported once
    assert(!b.forwardsRadioFrames());
    assert(b.receive({2, 4}) == RAW_UART_WRONG_SENDER);

    // the CCU resumes its session, also from another port, without a new startconn
    assert(b.receive({0, 9, 2, id}, CCU, PORT + 1) == RAW_UART_OK);
    assert(b.sent(0) == bytes({2, 9, id}));
    assert(b.connection.remotePort() == PORT + 1);
    assert(b.led == "RG");
    assert(b.forwardsRadioFrames());
    assert(!b.connection.tick(b.now)); // the connect counts as a sign of life
}

static void testReconnectAfterBoardRestart()
{
    Board b;
    assert(b.receive({0, 1, 2, 77}) == RAW_UART_RECONNECT_REJECTED);
    assert(b.connection.isCcuRestartRequired());
    assert(b.connection.remotePort() == 0 && b.toCcu.empty() && b.led == "");

    // retries are reported once a minute
    b.now += SEC / 2;
    assert(b.receive({0, 2, 2, 77}) == RAW_UART_RECONNECT_REJECTED_AGAIN);
    b.now += 60 * SEC;
    assert(b.receive({0, 3, 2, 77}) == RAW_UART_RECONNECT_REJECTED);

    // a restarted CCU opens a new session
    b.connect();
    assert(!b.connection.isCcuRestartRequired());

    // another address can neither break a running connection nor report a needed CCU restart
    assert(b.receive({0, 1, 2, 77}, OTHER) == RAW_UART_WRONG_SENDER);
    assert(!b.connection.isCcuRestartRequired());
    // a wrong identifier of the CCU itself does not break it either
    assert(b.receive({0, 1, 2, 77}) == RAW_UART_RECONNECT_REJECTED);
    assert(b.connection.remoteAddress() == CCU && b.forwardsRadioFrames());

    assert(b.receive({0, 1, 1}) == RAW_UART_OK); // version 1 clears it too
    assert(!b.connection.isCcuRestartRequired());
}

static void testKeepAlive()
{
    Board b;
    b.connection.tick(b.now);
    assert(b.toCcu.empty()); // not connected

    b.connect();
    int count = 0;
    for (int i = 0; i < 100; i++) // 10 s in steps of 100 ms
    {
        b.receive({2, 1});
        assert(!b.connection.tick(b.now));
        if (!b.toCcu.empty())
        {
            assert(b.sent(2).empty());
            count++;
        }
        b.now += SEC / 10;
    }
    assert(count >= 9 && count <= 10);
}

static void testInvalidPackets()
{
    Board b;
    unsigned char shortPacket[] = {0, 0, 0};
    assert(b.connection.handlePacket(shortPacket, 3, CCU, PORT, b.now) == RAW_UART_TOO_SHORT);
    assert(b.connection.handlePacket(shortPacket, 0, CCU, PORT, b.now) == RAW_UART_TOO_SHORT);

    unsigned char badConnect[] = {0, 5, 1, 0x92, 0x2e};
    assert(b.connection.handlePacket(badConnect, 5, CCU, PORT, b.now) == RAW_UART_BAD_CRC);
    assert(b.receive({0, 1, 3}) == RAW_UART_BAD_LENGTH);
    assert(b.receive({0, 1, 2}) == RAW_UART_BAD_LENGTH);
    assert(b.receive({0, 1, 1, 0}) == RAW_UART_BAD_LENGTH);
    assert(b.receive({0, 1}) == RAW_UART_BAD_LENGTH);
    assert(b.receive({7, 1, 0xfd}) == RAW_UART_WRONG_SENDER);
    assert(b.connection.remotePort() == 0 && b.toCcu.empty());

    b.connect();
    b.led = "";
    // only the connected CCU may control the board
    for (unsigned char type = 1; type < 8; type++)
    {
        assert(b.receive({type, 1}, OTHER) == RAW_UART_WRONG_SENDER);
        assert(b.receive({type, 1}, CCU, PORT + 1) == RAW_UART_WRONG_SENDER);
    }
    assert(b.receive({3, 1}) == RAW_UART_BAD_LENGTH);
    assert(b.receive({4, 1, 0}) == RAW_UART_BAD_LENGTH);
    assert(b.receive({5, 1, 0}) == RAW_UART_BAD_LENGTH);
    assert(b.receive({6, 1, 0}) == RAW_UART_BAD_LENGTH);
    assert(b.receive({7, 1}) == RAW_UART_BAD_LENGTH);
    assert(b.receive({8, 1}) == RAW_UART_UNKNOWN_TYPE);
    assert(b.receive({255, 1}) == RAW_UART_UNKNOWN_TYPE);
    assert(b.led == "" && b.resets == 0 && b.toModule.empty() && b.toCcu.empty());
    assert(b.connection.remotePort() == PORT && b.forwardsRadioFrames());

    // packets from others or with a wrong CRC do not keep the connection alive
    b.now += 5 * SEC + 1;
    b.receive({2, 1}, OTHER);
    unsigned char badKeepalive[] = {2, 0, 0x7f, 0x0c};
    assert(b.connection.handlePacket(badKeepalive, 4, CCU, PORT, b.now) == RAW_UART_BAD_CRC);
    assert(b.connection.tick(b.now));
}

static void testCommands()
{
    Board b;
    b.connect();

    const char *colors[] = {"", "R", "G", "RG", "B", "RB", "GB", "RGB"};
    for (unsigned char i = 0; i < 8; i++)
    {
        assert(b.receive({3, 1, i}) == RAW_UART_OK);
        assert(b.led == colors[i]);
    }

    assert(b.receive({4, 1}) == RAW_UART_OK);
    assert(b.resets == 1);

    assert(b.receive({6, 1}) == RAW_UART_OK);
    assert(!b.forwardsRadioFrames());
    assert(b.receive({5, 1}) == RAW_UART_OK);
    assert(b.forwardsRadioFrames());

    assert(b.receive({1, 1}) == RAW_UART_OK);
    assert(b.connection.remotePort() == 0 && b.connection.remoteAddress() == 0);
    assert(b.led == "");
    assert(!b.forwardsRadioFrames());
    assert(!b.connection.tick(b.now + 10 * SEC)); // a disconnect is not a timeout
}

static void testFrames()
{
    Board b;
    b.connect();

    // to the radio module, unchanged including escape bytes
    bytes frame = {0xfd, 0x00, 0x03, 0xfc, 0x7d, 0x01};
    bytes packet = {7, 1};
    packet.insert(packet.end(), frame.begin(), frame.end());
    assert(b.receive(packet) == RAW_UART_OK);
    assert(b.toModule.size() == 1 && b.toModule[0] == frame);
    assert(b.receive({7, 1, 0xaa}) == RAW_UART_OK); // smallest frame
    assert(b.toModule.size() == 2 && b.toModule[1] == bytes({0xaa}));

    // to the CCU
    assert(b.connection.handleRadioFrame(frame.data(), frame.size()));
    assert(b.sent(7) == frame);

    // the largest frame that fits into an Ethernet packet
    bytes large(1469, 0x55);
    assert(b.connection.handleRadioFrame(large.data(), 1468));
    assert(b.sent(7).size() == 1468);
    assert(!b.connection.handleRadioFrame(large.data(), 1469));
    assert(b.toCcu.empty());
}

static void testConnectFromOtherAddress()
{
    Board b;
    unsigned char id = b.connect();
    b.toCcu.clear();

    // nobody else can take over a live connection, with a new session or with the identifier
    assert(b.receive({0, 1, 2, 0}, OTHER) == RAW_UART_WRONG_SENDER);
    assert(b.receive({0, 1, 2, id}, OTHER) == RAW_UART_WRONG_SENDER);
    assert(b.receive({0, 1, 1}, OTHER) == RAW_UART_WRONG_SENDER);
    assert(b.connection.remoteAddress() == CCU && b.toCcu.empty() && b.forwardsRadioFrames());

    // these attempts do not keep a dead connection alive
    b.now += 5 * SEC;
    b.receive({0, 1, 2, 0}, OTHER);
    b.now += 1;
    assert(b.connection.tick(b.now));
    assert(b.receive({0, 1, 2, 0}, OTHER) == RAW_UART_OK);
    assert(b.connection.remoteAddress() == OTHER);

    // a restarted CCU software comes from the same address with another port
    assert(b.receive({0, 1, 2, 0}, OTHER, PORT + 1) == RAW_UART_OK);
    assert(b.connection.remotePort() == PORT + 1);
}

int main()
{
    testPacketFormat();
    testConnectV1();
    testConnectV2();
    testTimeoutAndReconnect();
    testReconnectAfterBoardRestart();
    testKeepAlive();
    testInvalidPackets();
    testCommands();
    testFrames();
    testConnectFromOtherAddress();
    printf("CCU connection tests passed\n");
    return 0;
}
