/* 
 *  hmframe.cpp is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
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

#include "hmframe.h"
#include <string.h>

#define CRC_INIT 0xd77f

static uint16_t crcUpdate(uint16_t crc, unsigned char chr)
{
    crc ^= chr << 8;
    for (int i = 0; i < 8; i++)
    {
        if (crc & 0x8000)
        {
            crc <<= 1;
            crc ^= 0x8005;
        }
        else
        {
            crc <<= 1;
        }
    }

    return crc;
}

uint16_t HMFrame::crc(unsigned char *buffer, uint16_t len)
{
    uint16_t crc = CRC_INIT;

    while (len--)
    {
        crc = crcUpdate(crc, *buffer++);
    }

    return crc;
}

bool HMFrame::hasValidCrc(const unsigned char *buffer, uint16_t len, bool escaped)
{
    uint16_t crc = CRC_INIT;
    uint16_t decodedLen = 0;
    bool isEscaped = false;

    for (uint16_t i = 0; i < len; i++)
    {
        unsigned char chr = buffer[i];

        if (escaped && chr == 0xfc)
        {
            isEscaped = true;
            continue;
        }

        crc = crcUpdate(crc, isEscaped ? chr | 0x80 : chr);
        isEscaped = false;
        decodedLen++;
    }

    // The CRC over the data and its own (big endian) CRC is always 0
    return decodedLen >= 8 && crc == 0;
}

bool HMFrame::TryParse(unsigned char *buffer, uint16_t len, HMFrame *frame)
{
    uint16_t crc;

    if (len < 8)
        return false;

    if (buffer[0] != 0xfd)
        return false;

    frame->data_len = ((buffer[1] << 8) | buffer[2]) - 3;
    if (frame->data_len + 8 != len)
        return false;

    crc = (buffer[len - 2] << 8) | buffer[len - 1];
    if (crc != HMFrame::crc(buffer, len - 2))
        return false;

    frame->destination = buffer[3];
    frame->counter = buffer[4];
    frame->command = buffer[5];
    frame->data = &buffer[6];

    return true;
}

HMFrame::HMFrame() : data_len(0)
{
}

uint16_t HMFrame::encode(unsigned char *buffer, uint16_t len, bool escaped)
{
    uint16_t crc;

    if (data_len + 8 > len)
        return 0;

    buffer[0] = 0xfd;
    buffer[1] = ((data_len + 3) >> 8) & 0xff;
    buffer[2] = (data_len + 3) & 0xff;
    buffer[3] = destination;
    buffer[4] = counter;
    buffer[5] = command;
    if (data_len > 0)
        memcpy(&(buffer[6]), data, data_len);

    crc = HMFrame::crc(buffer, data_len + 6);
    buffer[data_len + 6] = (crc >> 8) & 0xff;
    buffer[data_len + 7] = crc & 0xff;

    uint16_t res = data_len + 8;

    if (escaped)
    {
        for (uint16_t i = 1; i < res; i++)
        {
            if (buffer[i] == 0xfc || buffer[i] == 0xfd)
            {
                if (res >= len)
                    return 0;

                memmove(buffer + i + 1, buffer + i, res - i);
                buffer[i++] = 0xfc;
                buffer[i] &= 0x7f;
                res++;
            }
        }
    }

    return res;
}
