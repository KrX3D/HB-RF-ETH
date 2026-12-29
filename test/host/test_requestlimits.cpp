// Host unit tests for input that must not exhaust the stack or overrun a buffer.
// Build and run: test/host/run.sh
#include <assert.h>
#include <stdio.h>
#include <string>
#include "jsonhelpers.h"
#include "linereader.h"
#include "loglimiter.h"

static void testNesting()
{
    assert(isJsonNestingOk("", 2));
    assert(isJsonNestingOk("{\"password\":\"secret\"}", 2));
    assert(isJsonNestingOk("{\"a\":[1,2],\"b\":[3]}", 2)); // side by side is not nested
    assert(!isJsonNestingOk("{\"a\":[[1]]}", 2));
    assert(!isJsonNestingOk(std::string(1000, '[').c_str(), 8));
    assert(!isJsonNestingOk(std::string(1000, '{').c_str(), 8));

    // brackets in strings do not count, an escaped quote does not end the string
    assert(isJsonNestingOk("{\"password\":\"[[[{{{\"}", 1));
    assert(isJsonNestingOk("{\"password\":\"\\\"[[[\"}", 1));
    assert(!isJsonNestingOk("{\"password\":\"\\\\\",\"x\":[[[1]]]}", 2));
}

static void testLineReader()
{
    std::string line;
    int lines = 0;
    LineReader reader([&](unsigned char *buffer, uint16_t len) { line.assign((char *)buffer, len); lines++; });
    auto append = [&](const std::string &s) { for (char c : s) reader.Append((unsigned char)c); };

    append("$GPRMC,1\r\n");
    assert(lines == 1 && line == std::string("$GPRMC,1") + '\0');

    append(std::string(1023, 'a') + "\n"); // longest line
    assert(lines == 2 && line.size() == 1024);

    append(std::string(5000, 'b') + "\n"); // dropped completely
    assert(lines == 2);

    append("ok\n");
    assert(lines == 3 && line == std::string("ok") + '\0');
}

static void testLogLimiter()
{
    LogLimiter limiter;
    int64_t now = 5000000;
    assert(limiter.allow(now));
    assert(!limiter.allow(now) && !limiter.allow(now + 999999));
    assert(limiter.allow(now + 1000000));
}

int main()
{
    testLogLimiter();
    testNesting();
    testLineReader();
    printf("Input limit tests passed\n");
    return 0;
}
