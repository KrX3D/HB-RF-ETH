/* 
 *  sysinfo.cpp is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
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

#include <algorithm>
#include "sysinfo.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_app_desc.h"
#include "esp_mac.h"
#include "pins.h"

#define DEFAULT_VREF 1100

static const char *TAG = "SysInfo";

static double _cpuUsage;
static char _serial[13];
static const char *_currentVersion;
static board_type_t _board;

void updateCPUUsageTask(void *arg)
{
    TaskStatus_t *taskStatus = (TaskStatus_t *)malloc(25 * sizeof(TaskStatus_t));

    TaskHandle_t idle0Task = xTaskGetIdleTaskHandleForCore(0);
    TaskHandle_t idle1Task = xTaskGetIdleTaskHandleForCore(1);

    uint32_t totalRunTime = 0, idleRunTime = 0, lastTotalRunTime = 0, lastIdleRunTime = 0;

    for (;;)
    {
        vTaskDelay(1000 / portTICK_PERIOD_MS);

        UBaseType_t taskCount = uxTaskGetSystemState(taskStatus, 25, &totalRunTime);

        idleRunTime = 0;

        if (totalRunTime > 0)
        {
            for (int i = 0; i < taskCount; i++)
            {
                TaskStatus_t ts = taskStatus[i];

                if (ts.xHandle == idle0Task || ts.xHandle == idle1Task)
                {
                    idleRunTime += ts.ulRunTimeCounter;
                }
            }
        }

        double usage = 100.0 - ((idleRunTime - lastIdleRunTime) * 100.0 / ((totalRunTime - lastTotalRunTime) * 2));

        // The idle and total times are not read at the same moment, so an idle board can come out slightly below 0
        _cpuUsage = std::clamp(usage, 0.0, 100.0);

        lastIdleRunTime = idleRunTime;
        lastTotalRunTime = totalRunTime;
    }

    free(taskStatus);
    vTaskDelete(NULL);
}

// Voltage in mV, 0 if it could not be measured
static int get_voltage(adc_unit_t adc_unit, adc_channel_t adc_channel)
{
    int raw = 0;
    int voltage = 0;

    adc_oneshot_unit_handle_t adc;
    adc_oneshot_unit_init_cfg_t unit_config = {};
    unit_config.unit_id = adc_unit;
    if (adc_oneshot_new_unit(&unit_config, &adc) != ESP_OK)
        return 0;

    adc_oneshot_chan_cfg_t channel_config = {};
    channel_config.atten = ADC_ATTEN_DB_12;
    channel_config.bitwidth = ADC_BITWIDTH_12;

    adc_cali_line_fitting_config_t cali_config = {};
    cali_config.unit_id = adc_unit;
    cali_config.atten = channel_config.atten;
    cali_config.bitwidth = channel_config.bitwidth;
    cali_config.default_vref = DEFAULT_VREF;

    adc_cali_handle_t cali;
    if (adc_oneshot_config_channel(adc, adc_channel, &channel_config) == ESP_OK &&
        adc_oneshot_read(adc, adc_channel, &raw) == ESP_OK &&
        adc_cali_create_scheme_line_fitting(&cali_config, &cali) == ESP_OK)
    {
        adc_cali_raw_to_voltage(cali, raw, &voltage);
        adc_cali_delete_scheme_line_fitting(cali);
    }

    adc_oneshot_del_unit(adc);
    return voltage;
}

board_type_t detectBoard()
{
    int voltage = get_voltage(BOARD_REV_SENSE_UNIT, BOARD_REV_SENSE_CHANNEL);

    switch (voltage) // R31/R32
    {
    case 400 ... 700: // 10K/2K
        return BOARD_TYPE_REV_1_10_PUB;

    case 1500 ... 1800: // 10K/10K
        return BOARD_TYPE_REV_1_8_SK;

    case 2600 ... 2900: // 2K/10K
        return BOARD_TYPE_REV_1_8_PUB;

    case 2901 ... 3200: // 1K/12K
        return BOARD_TYPE_REV_1_10_SK;

    default:
        ESP_LOGW(TAG, "Could not determine board, voltage: %d", voltage);
        return BOARD_TYPE_UNKNOWN;
    }
}

SysInfo::SysInfo()
{
    xTaskCreate(updateCPUUsageTask, "UpdateCPUUsage", 4096, NULL, 3, NULL);

    uint8_t baseMac[6];
    esp_read_mac(baseMac, ESP_MAC_ETH);
    snprintf(_serial, sizeof(_serial), "%02X%02X%02X%02X%02X%02X", baseMac[0], baseMac[1], baseMac[2], baseMac[3], baseMac[4], baseMac[5]);

    _currentVersion = esp_app_get_description()->version;

    _board = detectBoard();
}

double SysInfo::getCpuUsage()
{
    return _cpuUsage;
}

double SysInfo::getMemoryUsage()
{
    multi_heap_info_t info;
    heap_caps_get_info(&info, MALLOC_CAP_INTERNAL);

    return 100.0 - (info.total_free_bytes * 100.0 / (info.total_free_bytes + info.total_allocated_bytes));
}

uint32_t SysInfo::getMinFreeHeap()
{
    return heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
}

uint32_t SysInfo::getLargestFreeBlock()
{
    return heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
}

const char *SysInfo::getSerialNumber()
{
    return _serial;
}

board_type_t SysInfo::getBoardType()
{
    return _board;
}

const char *SysInfo::getCurrentVersion()
{
    return _currentVersion;
}
