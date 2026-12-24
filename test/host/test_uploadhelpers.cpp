// Host unit tests for include/uploadhelpers.h, run with test/host/run.sh
#undef NDEBUG
#include <algorithm>
#include <assert.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "uploadhelpers.h"

#define MAX_TIMEOUTS 3

static const std::string HEADER = "--b\r\nContent-Disposition: form-data; name=\"file\"; filename=\"f.bin\"\r\n"
                                  "Content-Type: application/octet-stream\r\n\r\n";
static const std::string TRAILER = "\r\n--b--\r\n";

struct FakeUpload
{
    std::string body;
    size_t chunk;                     // most bytes returned by one receive
    std::vector<int> script;          // results returned before any data at position scriptAt
    size_t scriptAt = 0;
    size_t failWriteAt = std::string::npos;
    size_t pos = 0;
    std::string written;
};

static int fakeRecv(void *ctx, char *buf, int len)
{
    FakeUpload *u = (FakeUpload *)ctx;
    assert(len > 0);
    if (u->pos >= u->scriptAt && !u->script.empty())
    {
        int result = u->script.front();
        u->script.erase(u->script.begin());
        return result;
    }
    size_t n = std::min({(size_t)len, u->chunk, u->body.size() - u->pos});
    memcpy(buf, u->body.data() + u->pos, n);
    u->pos += n;
    return (int)n;
}

static bool fakeWrite(void *ctx, const char *data, int len)
{
    FakeUpload *u = (FakeUpload *)ctx;
    assert(len > 0);
    if (u->written.size() + len > u->failWriteAt)
        return false;
    u->written.append(data, len);
    return true;
}

static upload_result_t run(FakeUpload &u, size_t contentLength)
{
    // on the heap and exactly sized, so that the address sanitizer sees any overrun
    std::vector<char> buf(256, 'x');
    return receiveUpload(fakeRecv, fakeWrite, &u, contentLength, buf.data(), (int)buf.size(), MAX_TIMEOUTS);
}

int main()
{
    std::string image;
    for (int i = 0; i < 5000; i++)
        image += (char)(i * 7);
    image[0] = (char)0xE9;
    image.replace(1000, 4, "\r\n\r\n"); // must not be taken for the end of the header
    const std::string body = HEADER + image + TRAILER;

    // every way to split the body, also in the middle of the part header
    for (size_t chunk = 1; chunk <= 256; chunk++)
    {
        FakeUpload u = {body, chunk};
        assert(run(u, body.size()) == UPLOAD_OK);
        assert(u.written == image + TRAILER);
    }

    // short timeouts at any position lose and add nothing
    for (size_t at : {(size_t)0, (size_t)10, HEADER.size(), HEADER.size() + 2000})
    {
        FakeUpload u = {body, 100, {UPLOAD_RECV_TIMEOUT, UPLOAD_RECV_TIMEOUT}, at};
        assert(run(u, body.size()) == UPLOAD_OK);
        assert(u.written == image + TRAILER);
    }

    // a stalled upload is given up
    {
        FakeUpload u = {body, 100, std::vector<int>(100, UPLOAD_RECV_TIMEOUT), 2000};
        assert(run(u, body.size()) == UPLOAD_TIMEOUT);
        assert(u.script.size() == 100 - MAX_TIMEOUTS);
    }

    // connection closed or broken: before the first byte, in the header and in the image
    for (size_t at : {(size_t)0, (size_t)10, (size_t)2000})
    {
        for (int error : {0, -1, -2})
        {
            FakeUpload u = {body, 100, {error}, at};
            assert(run(u, body.size()) == UPLOAD_CONNECTION);
        }
    }

    // no part header: longer and shorter than the buffer
    for (size_t size : {(size_t)5000, (size_t)20})
    {
        FakeUpload u = {std::string(size, 'a'), 100};
        assert(run(u, size) == UPLOAD_BAD_REQUEST);
        assert(u.written.empty());
    }

    // empty body and header without data
    {
        FakeUpload u = {"", 100};
        assert(run(u, 0) == UPLOAD_BAD_REQUEST);
        FakeUpload h = {HEADER, 100};
        assert(run(h, HEADER.size()) == UPLOAD_BAD_REQUEST);
        assert(h.written.empty());
    }

    // write errors stop the upload at once
    {
        FakeUpload u = {body, 100};
        u.failWriteAt = 1000;
        assert(run(u, body.size()) == UPLOAD_WRITE_ERROR);
        assert(u.pos < 1500);
    }

    printf("uploadhelpers: all tests passed\n");
    return 0;
}
