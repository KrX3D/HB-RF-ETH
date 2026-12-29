/* 
 *  rtc.cpp is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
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

#include <stdint.h>
#include "rtc.h"
#include "esp_log.h"

static const char *TAG = "RTC";

static uint8_t bcd2bin(uint8_t val)
{
    return val - 6 * (val >> 4);
}

static uint8_t bin2bcd(uint8_t val)
{
    return val + 6 * (val / 10);
}

const uint8_t daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

#define I2C_TIMEOUT_MS 50

static i2c_master_bus_handle_t _bus = NULL;

static void i2c_master_init()
{
    if (_bus)
        return;

    i2c_master_bus_config_t bus_config = {};
    bus_config.i2c_port = I2C_NUM_0;
    bus_config.sda_io_num = HM_SDA_PIN;
    bus_config.scl_io_num = HM_SCL_PIN;
    bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_config.glitch_ignore_cnt = 7;
    bus_config.flags.enable_internal_pullup = true;
    ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_new_master_bus(&bus_config, &_bus));
}

Rtc *Rtc::detect()
{
    RtcDS3231 *ds3231 = new RtcDS3231();
    if (ds3231->begin())
    {
        ESP_LOGI(TAG, "DS3231 RTC found and initialized.");
        return ds3231;
    }
    else
    {
        delete ds3231;
    }

    RtcRX8130 *rx9130 = new RtcRX8130();
    if (rx9130->begin())
    {
        ESP_LOGI(TAG, "RX9130 RTC found and initialized.");
        return rx9130;
    }
    else
    {
        delete rx9130;
    }

    ESP_LOGE(TAG, "No RTC found.");
    return NULL;
}

Rtc::Rtc(uint8_t address, uint8_t reg_start) : _address(address), _reg_start(reg_start)
{
    i2c_master_init();

    i2c_device_config_t device_config = {};
    device_config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    device_config.device_address = address;
    device_config.scl_speed_hz = 100000;
    if (_bus)
        ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_master_bus_add_device(_bus, &device_config, &_device));
}

Rtc::~Rtc()
{
    if (_device)
        i2c_master_bus_rm_device(_device);
}

bool Rtc::begin()
{
    return _device && i2c_master_probe(_bus, _address, I2C_TIMEOUT_MS) == ESP_OK;
}

struct timeval Rtc::GetTime()
{
    struct timeval res = {};

    uint8_t rawData[7] = {0};

    esp_err_t ret = i2c_master_transmit_receive(_device, &_reg_start, 1, rawData, sizeof(rawData), I2C_TIMEOUT_MS);

    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Could not read time from RTC");
        res.tv_sec = 0;
        res.tv_usec = 0;
        return res;
    }

    res.tv_sec = bcd2bin(rawData[0]);         // seconds
    res.tv_sec += bcd2bin(rawData[1]) * 60;   // minutes
    res.tv_sec += bcd2bin(rawData[2]) * 3600; // hours

    uint16_t days = bcd2bin(rawData[4]);
    uint8_t month = bcd2bin(rawData[5]);
    uint8_t year = bcd2bin(rawData[6]);

    for (uint8_t i = 1; i < month; ++i)
    {
        days += daysInMonth[i - 1];
    }

    if (month > 2 && year % 4 == 0)
        days++;

    days += 365 * year + (year + 3) / 4 - 1;

    res.tv_sec += days * 86400;

    res.tv_sec += 10957 * 86400; // epoch diff 1970 vs. 2000

    return res;
}

void Rtc::SetTime(struct timeval now)
{
    now.tv_sec -= 10957 * 86400; // epoch diff 1970 vs. 2000

    uint8_t seconds = now.tv_sec % 60;
    now.tv_sec /= 60;
    uint8_t minutes = now.tv_sec % 60;
    now.tv_sec /= 60;
    uint8_t hours = now.tv_sec % 24;

    uint16_t days = now.tv_sec / 24;

    uint8_t leap;
    uint8_t year;

    for (year = 0;; year++)
    {
        leap = year % 4 == 0;
        if (days < 365 + leap)
            break;
        days -= 365 + leap;
    }

    uint8_t month;
    for (month = 1;; month++)
    {
        uint8_t daysPerMonth = daysInMonth[month - 1];
        if (leap && month == 2)
            ++daysPerMonth;
        if (days < daysPerMonth)
            break;
        days -= daysPerMonth;
    }
    days++;

    const uint8_t data[] = {_reg_start, bin2bcd(seconds), bin2bcd(minutes), bin2bcd(hours), 0, bin2bcd(days), bin2bcd(month), bin2bcd(year)};
    esp_err_t ret = i2c_master_transmit(_device, data, sizeof(data), I2C_TIMEOUT_MS);

    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Could not write time to RTC");
    }
}

RtcDS3231::RtcDS3231() : Rtc::Rtc(0x68, 0)
{
}

RtcRX8130::RtcRX8130() : Rtc::Rtc(0x32, 0x10)
{
}

bool RtcRX8130::begin()
{
    if (Rtc::begin())
    {
        const uint8_t data[] = {0x1f, 0x31};
        return i2c_master_transmit(_device, data, sizeof(data), I2C_TIMEOUT_MS) == ESP_OK;
    }
    else
    {
        return false;
    }
}
