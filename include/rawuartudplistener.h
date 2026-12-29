/* 
 *  rawuartudplistener.h is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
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

#pragma once

#include "lwip/opt.h"
#include "lwip/inet.h"
#include "lwip/udp.h"
#include "lwip/priv/tcpip_priv.h"
#include <atomic>
#define _Atomic(X) std::atomic<X>
#include "radiomoduleconnector.h"
#include "rawuartprotocol.h"
#include "loglimiter.h"

class RawUartUdpListener : FrameHandler, RawUartActions
{
private:
    RadioModuleConnector *_radioModuleConnector;
    RawUartConnection _connection;
    LogLimiter _logLimiter;
    udp_pcb *_pcb;
    QueueHandle_t _udp_queue;
    TaskHandle_t _tHandle = NULL;

    void handlePacket(pbuf *pb, ip4_addr_t addr, uint16_t port);

    // RawUartActions
    void setLED(bool red, bool green, bool blue);
    void resetModule();
    void sendToRadioModule(unsigned char *buffer, uint16_t len);
    void sendMessage(unsigned char command, unsigned char *buffer, size_t len);

public:
    RawUartUdpListener(RadioModuleConnector *radioModuleConnector);

    void handleFrame(unsigned char *buffer, uint16_t len);
    void handleEvent();

    ip4_addr_t getConnectedRemoteAddress();
    // true after the CCU tried to resume a session this board does not know (e.g. after a
    // power loss of the board). The CCU software has to be restarted to connect again.
    bool isCcuRestartRequired();

    void start();
    void stop();

    void _udpQueueHandler();
    bool _udpReceivePacket(pbuf *pb, const ip_addr_t *addr, uint16_t port);
};
