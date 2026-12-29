/* 
 *  jsonhelpers.h is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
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

// Kept free of ESP-IDF dependencies so it can be unit tested on the host, see test/host.

// cJSON parses recursively, up to 1000 levels and about 128 bytes of stack for each. A short
// request like "[[[[..." would overflow the stack of the HTTP server, so check the depth first.
static inline bool isJsonNestingOk(const char *json, int maxDepth)
{
    int depth = 0;
    bool inString = false;

    for (; *json; json++)
    {
        if (inString)
        {
            if (*json == '\\' && json[1])
                json++;
            else if (*json == '"')
                inString = false;
        }
        else if (*json == '"')
        {
            inString = true;
        }
        else if (*json == '[' || *json == '{')
        {
            if (++depth > maxDepth)
                return false;
        }
        else if (*json == ']' || *json == '}')
        {
            depth--;
        }
    }
    return true;
}
