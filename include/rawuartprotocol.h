/* 
 *  rawuartprotocol.h is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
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

// State and packet format of the CCU connection (raw-uart over UDP), kept free of
// ESP-IDF dependencies so it can be unit tested on the host, see test/host.
//
// Index 0 - Type, see raw_uart_type_t
// Index 1 - Counter
// Index 2..n-2 - Payload
// Index n-2,n-1 - CRC16
//
// Payload:
//   Keepalive: Empty
//   Connect: 1 Byte: Protocol version, version 2 also has 1 Byte: Endpoint identifier (0 for a new session)
//   LED: 1 Byte: Bit 0 R, Bit 1 G, Bit 2 B
//   Reset, StartConn, EndConn: Empty
//   Frame: Frame-Data

#include <atomic>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "hmframe.h"

typedef enum
{
    RAW_UART_CONNECT = 0,
    RAW_UART_DISCONNECT = 1,
    RAW_UART_KEEPALIVE = 2,
    RAW_UART_LED = 3,
    RAW_UART_RESET = 4,
    RAW_UART_STARTCONN = 5,
    RAW_UART_ENDCONN = 6,
    RAW_UART_FRAME = 7,
} raw_uart_type_t;

typedef enum
{
    RAW_UART_OK,
    RAW_UART_TOO_SHORT,
    RAW_UART_WRONG_SENDER,
    RAW_UART_BAD_CRC,
    RAW_UART_BAD_LENGTH, // the length (or connect version) does not fit the packet type
    RAW_UART_UNKNOWN_TYPE,
    RAW_UART_RECONNECT_REJECTED,       // unknown endpoint identifier, the CCU software has to be restarted
    RAW_UART_RECONNECT_REJECTED_AGAIN, // the same, but already reported within the last minute
} raw_uart_result_t;

#define RAW_UART_OVERHEAD 4 // type, counter and CRC
#define RAW_UART_MAX_FRAME (1500 - 28 - RAW_UART_OVERHEAD)
#define RAW_UART_TIMEOUT_US 5000000
#define RAW_UART_KEEPALIVE_US 1000000
#define RAW_UART_REJECT_LOG_US 60000000

// What the connection needs from the board
class RawUartActions
{
public:
    virtual void setLED(bool red, bool green, bool blue) = 0;
    virtual void resetModule() = 0;
    virtual void sendToRadioModule(unsigned char *buffer, uint16_t len) = 0;
    virtual void sendMessage(unsigned char command, unsigned char *buffer, size_t len) = 0;
};

// handlePacket and tick have to be called from the same task, everything else is safe from any task.
// Addresses are only compared and stored, so their byte order does not matter.
class RawUartConnection
{
private:
    RawUartActions *_actions;
    std::atomic<uint32_t> _remoteAddress{0};
    std::atomic<uint16_t> _remotePort{0}; // 0 = not connected
    std::atomic<bool> _connectionStarted{false};
    std::atomic<int> _counter{0};
    std::atomic<int> _endpointConnectionIdentifier{1};
    std::atomic<bool> _ccuRestartRequired{false};
    int64_t _lastReceivedKeepAlive = 0;
    int64_t _nextKeepAliveSentOut = 0;
    int64_t _lastRejectLog = 0;

    raw_uart_result_t handleConnect(unsigned char *data, size_t length, uint32_t address, uint16_t port, int64_t now)
    {
        unsigned char response[3];

        if (length == 5 && data[2] == 1)
        { // protocol version 1
            _endpointConnectionIdentifier += 2;
            _connectionStarted = false;
        }
        else if (length == 6 && data[2] == 2)
        {
            if (data[3] == 0)
            {
                _endpointConnectionIdentifier += 2;
                _connectionStarted = false;
            }
            else if (data[3] != (_endpointConnectionIdentifier & 0xff))
            {
                // The CCU retries every 500 ms, only report it once a minute
                bool report = !_ccuRestartRequired || now - _lastRejectLog > RAW_UART_REJECT_LOG_US;
                if (report)
                    _lastRejectLog = now;
                _ccuRestartRequired = true;
                return report ? RAW_UART_RECONNECT_REJECTED : RAW_UART_RECONNECT_REJECTED_AGAIN;
            }
        }
        else
        {
            return RAW_UART_BAD_LENGTH;
        }

        // port 0 first: no messages are sent while the address changes
        _remotePort = 0;
        _remoteAddress = address;
        _remotePort = port;
        _ccuRestartRequired = false;
        _actions->setLED(true, true, false);
        response[0] = data[2];
        response[1] = data[1];
        response[2] = _endpointConnectionIdentifier;
        _actions->sendMessage(RAW_UART_CONNECT, response, data[2] == 1 ? 2 : 3);
        return RAW_UART_OK;
    }

public:
    RawUartConnection(RawUartActions *actions) : _actions(actions) {}

    uint16_t remotePort() { return _remotePort; }
    uint32_t remoteAddress() { return _remoteAddress; }
    int endpointIdentifier() { return _endpointConnectionIdentifier; }
    bool isCcuRestartRequired() { return _ccuRestartRequired; }

    // Handles a packet from the network, now is in microseconds
    raw_uart_result_t handlePacket(unsigned char *data, size_t length, uint32_t address, uint16_t port, int64_t now)
    {
        if (length < RAW_UART_OVERHEAD)
            return RAW_UART_TOO_SHORT;

        if (data[0] != RAW_UART_CONNECT && (address != _remoteAddress || port != _remotePort))
            return RAW_UART_WRONG_SENDER;

        if (((data[length - 2] << 8) | data[length - 1]) != HMFrame::crc(data, length - 2))
            return RAW_UART_BAD_CRC;

        // The protocol has no authentication, so at least a live connection cannot be taken over from
        // another address. A CCU that moved to a new address can connect after the timeout.
        if (_remotePort != 0 && address != _remoteAddress)
            return RAW_UART_WRONG_SENDER;

        _lastReceivedKeepAlive = now;

        switch (data[0])
        {
        case RAW_UART_CONNECT:
            return handleConnect(data, length, address, port, now);

        case RAW_UART_DISCONNECT:
            _remotePort = 0;
            _connectionStarted = false;
            _remoteAddress = 0;
            _actions->setLED(false, false, false);
            break;

        case RAW_UART_KEEPALIVE:
            break;

        case RAW_UART_LED:
            if (length != 5)
                return RAW_UART_BAD_LENGTH;
            _actions->setLED(data[2] & 1, data[2] & 2, data[2] & 4);
            break;

        case RAW_UART_RESET:
            if (length != 4)
                return RAW_UART_BAD_LENGTH;
            _actions->resetModule();
            break;

        case RAW_UART_STARTCONN:
            if (length != 4)
                return RAW_UART_BAD_LENGTH;
            _connectionStarted = true;
            break;

        case RAW_UART_ENDCONN:
            if (length != 4)
                return RAW_UART_BAD_LENGTH;
            _connectionStarted = false;
            break;

        case RAW_UART_FRAME:
            if (length < 5)
                return RAW_UART_BAD_LENGTH;
            _actions->sendToRadioModule(&data[2], length - RAW_UART_OVERHEAD);
            break;

        default:
            return RAW_UART_UNKNOWN_TYPE;
        }

        return RAW_UART_OK;
    }

    // Forwards a frame of the radio module to the CCU, returns false if it is too large
    bool handleRadioFrame(unsigned char *buffer, uint16_t len)
    {
        if (!_connectionStarted)
            return true;

        if (len > RAW_UART_MAX_FRAME)
            return false;

        _actions->sendMessage(RAW_UART_FRAME, buffer, len);
        return true;
    }

    // Has to be called regularly, returns true if the connection has just timed out.
    // A timeout keeps the session: the CCU can resume it with its endpoint identifier.
    bool tick(int64_t now)
    {
        bool timedOut = false;

        if (_remotePort == 0)
            return false;

        if (now > _lastReceivedKeepAlive + RAW_UART_TIMEOUT_US)
        {
            _remotePort = 0;
            _remoteAddress = 0;
            _actions->setLED(true, false, false);
            timedOut = true;
        }

        if (now > _nextKeepAliveSentOut)
        {
            _nextKeepAliveSentOut = now + RAW_UART_KEEPALIVE_US;
            _actions->sendMessage(RAW_UART_KEEPALIVE, NULL, 0);
        }

        return timedOut;
    }

    // Writes a complete packet of len + RAW_UART_OVERHEAD bytes to packet
    void buildPacket(unsigned char *packet, unsigned char command, const unsigned char *buffer, size_t len)
    {
        packet[0] = command;
        packet[1] = (unsigned char)_counter++;

        if (len)
            memcpy(packet + 2, buffer, len);

        uint16_t crc = HMFrame::crc(packet, len + 2);
        packet[len + 2] = crc >> 8;
        packet[len + 3] = crc & 0xff;
    }
};
