/* 
 *  uploadhelpers.h is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
 *  
 *  Copyright 2026 HB-RF-ETH contributors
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

#pragma once

// Receives the multipart body of a manual firmware upload, kept free of
// ESP-IDF dependencies so it can be unit tested on the host, see test/host.

#include <stddef.h>
#include <string.h>

typedef enum
{
    UPLOAD_OK = 0,
    UPLOAD_BAD_REQUEST,   // the part header is missing, too long or not followed by data
    UPLOAD_TIMEOUT,       // too many receive timeouts in a row
    UPLOAD_CONNECTION,    // connection closed or failed before everything was received
    UPLOAD_WRITE_ERROR,   // writeFn failed
} upload_result_t;

// Return value of recvFn if nothing arrived in time, the upload can go on
#define UPLOAD_RECV_TIMEOUT -3

// Returns the offset of the data behind the first empty line or -1 if there is none yet.
// The buffer is binary and not zero terminated.
static inline int findPartData(const char *buf, int len)
{
    for (int i = 0; i + 4 <= len; i++)
    {
        if (memcmp(buf + i, "\r\n\r\n", 4) == 0)
            return i + 4;
    }
    return -1;
}

// Receives contentLength bytes, skips the header of the first part and passes the rest to writeFn.
// The closing boundary and further parts are passed on too, they follow the firmware image and are ignored.
// recvFn returns the number of bytes read, 0 if the connection was closed, UPLOAD_RECV_TIMEOUT or another value <0 on error.
// writeFn is only called with len > 0. The part header has to fit into buf.
static inline upload_result_t receiveUpload(int (*recvFn)(void *ctx, char *buf, int len),
                                            bool (*writeFn)(void *ctx, const char *data, int len),
                                            void *ctx, size_t contentLength,
                                            char *buf, int bufSize, int maxTimeouts)
{
    size_t remaining = contentLength;
    int headerLen = 0; // bytes of the incomplete part header in buf
    int timeouts = 0;
    bool inData = false;
    bool written = false;

    while (remaining > 0)
    {
        int space = bufSize - headerLen;
        if (space == 0)
            return UPLOAD_BAD_REQUEST;

        int received = recvFn(ctx, buf + headerLen, remaining < (size_t)space ? (int)remaining : space);
        if (received == UPLOAD_RECV_TIMEOUT)
        {
            if (++timeouts >= maxTimeouts)
                return UPLOAD_TIMEOUT;
            continue;
        }
        if (received <= 0)
            return UPLOAD_CONNECTION;

        timeouts = 0;
        remaining -= received;

        const char *data = buf;
        int dataLen = received;
        if (!inData)
        {
            headerLen += received;
            int offset = findPartData(buf, headerLen);
            if (offset < 0)
                continue;

            inData = true;
            data = buf + offset;
            dataLen = headerLen - offset;
            headerLen = 0;
        }

        if (dataLen > 0)
        {
            if (!writeFn(ctx, data, dataLen))
                return UPLOAD_WRITE_ERROR;
            written = true;
        }
    }

    return written ? UPLOAD_OK : UPLOAD_BAD_REQUEST;
}
