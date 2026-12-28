// Host unit test for the radio module frames (src/hmframe.cpp, src/streamparser.cpp)
// Build and run: test/host/run.sh
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hmframe.h"
#include "streamparser.h"

typedef std::vector<unsigned char> bytes;

// "Co_CPU_App" message of a HM-MOD-RPI-PCB, CRC calculated independently of HMFrame::crc
static const bytes CO_CPU_APP = {0xfd, 0x00, 0x0d, 0x00, 0x00, 0x00, 'C', 'o', '_', 'C', 'P', 'U', '_', 'A', 'p', 'p', 0xd8, 0x31};

static bytes encode(uint8_t destination, uint8_t counter, uint8_t command, bytes data, bool escaped)
{
    HMFrame frame;
    frame.destination = destination;
    frame.counter = counter;
    frame.command = command;
    frame.data = data.data();
    frame.data_len = data.size();
    bytes buffer(2 * (data.size() + 8)); // every byte could be escaped
    buffer.resize(frame.encode(buffer.data(), buffer.size(), escaped));
    return buffer;
}

static std::vector<bytes> parse(const bytes &stream, bool decodeEscaped)
{
    std::vector<bytes> frames;
    StreamParser parser(decodeEscaped, [&](unsigned char *buffer, uint16_t len) { frames.push_back(bytes(buffer, buffer + len)); });
    bytes copy = stream;
    parser.append(copy.data(), copy.size());
    return frames;
}

static bytes concat(std::vector<bytes> parts)
{
    bytes res;
    for (bytes &part : parts)
        res.insert(res.end(), part.begin(), part.end());
    return res;
}

static void testTryParse()
{
    HMFrame frame;
    bytes f = CO_CPU_APP;
    assert(HMFrame::crc(f.data(), f.size() - 2) == 0xd831);
    assert(HMFrame::TryParse(f.data(), f.size(), &frame));
    assert(frame.destination == HM_DST_HMSYSTEM && frame.counter == 0 && frame.command == 0);
    assert(frame.data_len == 10 && memcmp(frame.data, "Co_CPU_App", 10) == 0);

    // every single wrong bit is detected
    for (size_t i = 0; i < f.size() * 8; i++)
    {
        f[i / 8] ^= 1 << (i % 8);
        assert(!HMFrame::TryParse(f.data(), f.size(), &frame));
        f[i / 8] ^= 1 << (i % 8);
    }

    // truncated or with an additional byte
    for (size_t len = 0; len < f.size(); len++)
    {
        bytes part(f.begin(), f.begin() + len);
        assert(!HMFrame::TryParse(part.data(), len, &frame));
    }
    f.push_back(0);
    assert(!HMFrame::TryParse(f.data(), f.size(), &frame));

    // a length field below the 3 header bytes
    for (unsigned char len = 0; len < 3; len++)
    {
        bytes small = {0xfd, 0, len, 0, 0, 0};
        uint16_t crc = HMFrame::crc(small.data(), 6);
        small.push_back(crc >> 8);
        small.push_back(crc & 0xff);
        assert(!HMFrame::TryParse(small.data(), small.size(), &frame));
    }
}

static void testEncode()
{
    bytes data(CO_CPU_APP.begin() + 6, CO_CPU_APP.end() - 2);
    assert(encode(0, 0, 0, data, false) == CO_CPU_APP);
    assert(encode(HM_DST_HMSYSTEM, 0, 3, {}, false) == bytes({0xfd, 0, 3, 0, 0, 3, 0x18, 0x0a}));
    assert(encode(HM_DST_COMMON, 1, 1, {}, true) == bytes({0xfd, 0, 3, 0xfe, 1, 1, 0x92, 0x1d}));

    // the frame prefix is not escaped, everything else is, also in the CRC
    assert(encode(0, 46, 3, {}, false) == bytes({0xfd, 0, 3, 0, 46, 3, 0xfc, 0x0a}));
    assert(encode(0, 46, 3, {}, true) == bytes({0xfd, 0, 3, 0, 46, 3, 0xfc, 0x7c, 0x0a}));
    bytes escaped = encode(1, 2, 3, {0xfc, 0xfd, 0xfe}, true);
    assert(bytes(escaped.begin() + 6, escaped.begin() + 11) == bytes({0xfc, 0x7c, 0xfc, 0x7d, 0xfe}));

    // buffer too small
    HMFrame frame;
    unsigned char buffer[8];
    frame.destination = frame.counter = frame.command = 0;
    frame.data = NULL;
    assert(frame.encode(buffer, 7, false) == 0);
    assert(frame.encode(buffer, 8, false) == 8);

    // the added escape bytes count as well, here for the counter and two data bytes
    data = {0xfc, 0x11, 0xfd};
    frame.counter = 0xfd;
    frame.data = data.data();
    frame.data_len = data.size();
    bytes expected = encode(0, 0xfd, 0, data, true);
    assert(expected.size() == 14);
    for (size_t len = 0; len <= expected.size(); len++)
    {
        bytes exact(len); // own allocation, so that the sanitizer sees a write behind it
        assert(frame.encode(exact.data(), len, true) == (len < expected.size() ? 0 : len));
        assert(len < expected.size() || exact == expected);
    }
}

// encode --> parse --> TryParse for all byte values and for lengths that need escaping
static void testRoundTrip()
{
    for (size_t len = 0; len < 600; len++)
    {
        bytes data;
        for (size_t i = 0; i < len; i++)
            data.push_back(i + len);
        bytes plain = encode(HM_DST_LLMAC, len, 0xfd, data, false);
        bytes escaped = encode(HM_DST_LLMAC, len, 0xfd, data, true);

        std::vector<bytes> decoded = parse(escaped, true);
        assert(decoded.size() == 1 && decoded[0] == plain);
        HMFrame frame;
        assert(HMFrame::TryParse(decoded[0].data(), decoded[0].size(), &frame));
        assert(frame.destination == HM_DST_LLMAC && frame.counter == (len & 0xff) && frame.command == 0xfd);
        assert(frame.data_len == len && bytes(frame.data, frame.data + frame.data_len) == data);

        // without decoding (CCU connection) the frame is passed on byte by byte
        std::vector<bytes> raw = parse(escaped, false);
        assert(raw.size() == 1 && raw[0] == escaped);
    }
}

static void testStream()
{
    for (int decode = 0; decode < 2; decode++)
    {
        // garbage in front, two frames in a row
        std::vector<bytes> frames = parse(concat({{0x00, 0x12, 0x34}, CO_CPU_APP, CO_CPU_APP}), decode);
        assert(frames.size() == 2 && frames[0] == CO_CPU_APP && frames[1] == CO_CPU_APP);

        // bytes between frames are ignored
        frames = parse(concat({CO_CPU_APP, {0x01, 0x02}, CO_CPU_APP}), decode);
        assert(frames.size() == 2 && frames[1] == CO_CPU_APP);

        // a frame prefix ends a truncated frame, wherever it was cut off
        for (size_t len = 1; len < CO_CPU_APP.size(); len++)
        {
            bytes part(CO_CPU_APP.begin(), CO_CPU_APP.begin() + len);
            frames = parse(concat({part, CO_CPU_APP}), decode);
            assert(frames.size() == 1 && frames[0] == CO_CPU_APP);
        }
        frames = parse(concat({{0xfd, 0x00, 0xfc}, CO_CPU_APP}), decode); // cut off after an escape byte
        assert(frames.size() == 1 && frames[0] == CO_CPU_APP);

        // an oversized frame does not overflow the buffer
        bytes huge(5000, 0x11);
        huge[0] = 0xfd;
        huge[1] = 0x7f;
        frames = parse(concat({huge, CO_CPU_APP}), decode);
        assert(frames.size() == 2 && frames[0].size() == 2048 && frames[1] == CO_CPU_APP);

        // neither do escape bytes after it, while the buffer is still full
        huge.resize(2048);
        frames = parse(concat({huge, bytes(5000, 0xfc), CO_CPU_APP}), decode);
        assert(frames.size() == 2 && frames[0] == huge && frames[1] == CO_CPU_APP);
    }
}

static void testFlush()
{
    int count = 0;
    StreamParser parser(false, [&](unsigned char *, uint16_t) { count++; });
    bytes f = CO_CPU_APP;
    parser.append(f.data(), 10);
    parser.flush(); // UART error
    parser.append(f.data() + 10, f.size() - 10);
    assert(count == 0);
    parser.append(f.data(), 7); // split over several UART events
    parser.append(f.data() + 7, f.size() - 7);
    assert(count == 1);
}

int main()
{
    testTryParse();
    testEncode();
    testRoundTrip();
    testStream();
    testFlush();
    printf("Radio frame tests passed\n");
    return 0;
}
