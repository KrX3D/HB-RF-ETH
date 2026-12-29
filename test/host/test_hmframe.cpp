// Host unit test for the frame CRC check (src/hmframe.cpp) with frames from src/streamparser.cpp
// Build and run: test/host/run.sh
#include <stdio.h>
#include <assert.h>
#include "hmframe.h"
#include "streamparser.h"

static int valid, invalid;

// Sends the bytes through the stream parser, like RadioModuleConnector does
static void receive(unsigned char *data, uint16_t len, bool decodeEscaped)
{
    valid = invalid = 0;
    StreamParser parser(decodeEscaped, [&](unsigned char *buffer, uint16_t frameLen) {
        HMFrame::hasValidCrc(buffer, frameLen, !decodeEscaped) ? valid++ : invalid++;
    });
    parser.append(data, len);
}

int main()
{
    unsigned char payload[2];
    unsigned char buffer[32];
    int escapedCrc = 0;

    // all 2 byte payloads: covers escaped bytes (0xfc, 0xfd) in the payload and in the CRC
    for (int i = 0; i < 0x10000; i++)
    {
        payload[0] = i >> 8;
        payload[1] = i & 0xff;

        HMFrame frame;
        frame.counter = 0xfd;
        frame.destination = HM_DST_COMMON;
        frame.command = HM_CMD_COMMON_ACK;
        frame.data = payload;
        frame.data_len = sizeof(payload);

        uint16_t len = frame.encode(buffer, sizeof(buffer), true);
        if (buffer[len - 2] == 0xfc)
            escapedCrc++;

        for (int decodeEscaped = 0; decodeEscaped < 2; decodeEscaped++)
        {
            receive(buffer, len, decodeEscaped);
            assert(valid == 1 && invalid == 0);

            buffer[3] ^= 1; // destination, never escaped here
            receive(buffer, len, decodeEscaped);
            assert(valid == 0 && invalid == 1);
            buffer[3] ^= 1;
        }
    }
    assert(escapedCrc > 0);

    // valid CRC, but too short to be a frame
    unsigned char empty[] = {0xfd, 0, 0, 0, 0};
    uint16_t crc = HMFrame::crc(empty, 3);
    empty[3] = crc >> 8;
    empty[4] = crc & 0xff;
    assert(!HMFrame::hasValidCrc(empty, sizeof(empty), false));

    printf("All HMFrame tests passed\n");
    return 0;
}
