/* 
 *  loglimiter.h is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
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

#include <stdint.h>

// For errors that anybody in the network can cause. Writing a line to the serial console takes
// about 5 ms of CPU time, so logging every bad packet would keep a CPU busy and trigger the watchdog.
class LogLimiter
{
private:
    int64_t _next = 0;

public:
    // true at most once per second
    bool allow(int64_t nowUs)
    {
        if (nowUs < _next)
            return false;
        _next = nowUs + 1000000;
        return true;
    }
};
