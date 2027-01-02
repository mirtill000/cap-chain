/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"

#include <array>
#include <bmi270.h>
#include <cstring>
#include <esp_log.h>
#include <esp_rom_sys.h>

namespace {

constexpr char Tag[]              = "HAL-IMU";
constexpr std::uint8_t ImuAddress = 0x68;
constexpr int I2cTimeoutMs        = 100;
constexpr float AccelScale        = 8192.0f;
constexpr float GyroScale         = 32.768f;

i2c_master_dev_handle_t imu_device = nullptr;
bmi2_dev imu                       = {};
bool imu_ready                     = false;

BMI2_INTF_RETURN_TYPE imuRead(std::uint8_t reg, std::uint8_t* data, std::uint32_t size, void*)
{
    if (data == nullptr || size == 0 || size > 32) {
        return BMI2_E_INVALID_INPUT;
    }
    return i2c_master_transmit_receive(imu_device, &reg, 1, data, size, I2cTimeoutMs) == ESP_OK ? BMI2_OK
                                                                                                : BMI2_E_COM_FAIL;
}

BMI2_INTF_RETURN_TYPE imuWrite(std::uint8_t reg, const std::uint8_t* data, std::uint32_t size, void*)
{
    if (data == nullptr || size == 0 || size > 32) {
        return BMI2_E_INVALID_INPUT;
    }
    std::array<std::uint8_t, 33> buffer = {};
    buffer[0]                           = reg;
    std::memcpy(buffer.data() + 1, data, size);
    return i2c_master_transmit(imu_device, buffer.data(), size + 1, I2cTimeoutMs) == ESP_OK ? BMI2_OK : BMI2_E_COM_FAIL;
}

void imuDelay(std::uint32_t period, void*)
{
    esp_rom_delay_us(period);
}

// Both sensors together use almost one milliampere.
constexpr std::array<std::uint8_t, 2> ImuSensors = {BMI2_ACCEL, BMI2_GYRO};
constexpr std::uint32_t ImuUnusedMs              = 3000;
// The gyroscope needs 45 ms, and its filter a few readings more.
constexpr std::uint32_t GyroStartMs = 70;

bool imu_awake            = false;
std::uint32_t imu_read_at = 0;

// The sensor counts the steps by itself, with the accelerometer only, slow and mostly asleep.
constexpr std::array<std::uint8_t, 1> AccelOnly = {BMI2_ACCEL};
constexpr std::array<std::uint8_t, 1> GyroOnly  = {BMI2_GYRO};
constexpr std::array<std::uint8_t, 1> StepsOnly = {BMI2_STEP_COUNTER};

bool counting_steps = false;
bool accel_slow     = false;

bool setAccelSlow(bool slow)
{
    if (accel_slow == slow) {
        return true;
    }
    bmi2_sens_config config    = {};
    config.type                = BMI2_ACCEL;
    config.cfg.acc.odr         = slow ? BMI2_ACC_ODR_50HZ : BMI2_ACC_ODR_200HZ;
    config.cfg.acc.range       = BMI2_ACC_RANGE_4G;
    config.cfg.acc.bwp         = BMI2_ACC_NORMAL_AVG4;
    config.cfg.acc.filter_perf = slow ? BMI2_POWER_OPT_MODE : BMI2_PERF_OPT_MODE;
    if (bmi2_set_sensor_config(&config, 1, &imu) != BMI2_OK) {
        return false;
    }
    accel_slow = slow;
    return true;
}

// Nobody reads the movement: only what the steps need stays on.
bool restImu()
{
    bool done = bmi270_sensor_disable(GyroOnly.data(), GyroOnly.size(), &imu) == BMI2_OK;
    if (counting_steps) {
        done = done && setAccelSlow(true) && bmi270_sensor_enable(AccelOnly.data(), AccelOnly.size(), &imu) == BMI2_OK;
    } else {
        done = done && bmi270_sensor_disable(AccelOnly.data(), AccelOnly.size(), &imu) == BMI2_OK;
    }
    return done && bmi2_set_adv_power_save(BMI2_ENABLE, &imu) == BMI2_OK;
}

bool wakeImu()
{
    const bool done = bmi2_set_adv_power_save(BMI2_DISABLE, &imu) == BMI2_OK && setAccelSlow(false) &&
                      bmi270_sensor_enable(ImuSensors.data(), ImuSensors.size(), &imu) == BMI2_OK;
    if (!done) {
        ESP_LOGE(Tag, "failed to enable the BMI270 sensors");
    }
    imu_awake = done;
    return done;
}

}  // namespace

namespace hal::internal {

esp_err_t imuInit()
{
    if (i2cBus() == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    i2c_device_config_t device_config = {};
    device_config.dev_addr_length     = I2C_ADDR_BIT_LEN_7;
    device_config.device_address      = ImuAddress;
    device_config.scl_speed_hz        = 400000;
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(i2cBus(), &device_config, &imu_device), Tag,
                        "failed to attach BMI270");

    imu.intf            = BMI2_I2C_INTF;
    imu.read            = imuRead;
    imu.write           = imuWrite;
    imu.delay_us        = imuDelay;
    imu.intf_ptr        = &imu_device;
    imu.read_write_len  = 30;
    imu.config_file_ptr = nullptr;
    int8_t result       = bmi270_init(&imu);
    if (result != BMI2_OK) {
        ESP_LOGE(Tag, "BMI270 initialization failed: %d", result);
        return ESP_FAIL;
    }

    std::array<bmi2_sens_config, 2> sensor_config = {};
    sensor_config[0].type                         = BMI2_ACCEL;
    sensor_config[1].type                         = BMI2_GYRO;
    result = bmi2_get_sensor_config(sensor_config.data(), sensor_config.size(), &imu);
    if (result != BMI2_OK) {
        ESP_LOGE(Tag, "failed to read BMI270 configuration: %d", result);
        return ESP_FAIL;
    }
    sensor_config[0].cfg.acc.odr         = BMI2_ACC_ODR_200HZ;
    sensor_config[0].cfg.acc.range       = BMI2_ACC_RANGE_4G;
    sensor_config[0].cfg.acc.bwp         = BMI2_ACC_NORMAL_AVG4;
    sensor_config[0].cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;
    sensor_config[1].cfg.gyr.odr         = BMI2_GYR_ODR_200HZ;
    sensor_config[1].cfg.gyr.range       = BMI2_GYR_RANGE_1000;
    sensor_config[1].cfg.gyr.bwp         = BMI2_GYR_NORMAL_MODE;
    sensor_config[1].cfg.gyr.noise_perf  = BMI2_POWER_OPT_MODE;
    sensor_config[1].cfg.gyr.filter_perf = BMI2_PERF_OPT_MODE;
    result                               = bmi2_set_sensor_config(sensor_config.data(), sensor_config.size(), &imu);
    if (result != BMI2_OK) {
        ESP_LOGE(Tag, "failed to configure BMI270: %d", result);
        return ESP_FAIL;
    }

    if (!wakeImu()) {
        return ESP_FAIL;
    }
    imu_ready   = true;
    imu_read_at = GetHAL().millis();
    ESP_LOGI(Tag, "BMI270 initialized");
    return ESP_OK;
}

bool imuIsAwake()
{
    return imu_awake;
}

void imuUpdate(std::uint32_t now)
{
    if (!imu_ready || !imu_awake || now - imu_read_at < ImuUnusedMs) {
        return;
    }
    // Again later, if it does not answer.
    imu_read_at = now;
    if (!restImu()) {
        ESP_LOGW(Tag, "the BMI270 stays on");
        return;
    }
    imu_awake = false;
    ESP_LOGI(Tag, "%s", counting_steps ? "BMI270 counts steps" : "BMI270 off");
}

}  // namespace hal::internal

bool Hal::updateImuData()
{
    if (!imu_ready) {
        return false;
    }
    imu_read_at = millis();
    if (!imu_awake) {
        if (!wakeImu()) {
            return false;
        }
        // Only once, when an app begins to read: nobody has to deal with old values.
        vTaskDelay(pdMS_TO_TICKS(GyroStartMs));
    }
    bmi2_sens_data data = {};
    if (bmi2_get_sensor_data(&data, &imu) != BMI2_OK) {
        return false;
    }

    _busy_at = imu_read_at;
    // Match the simulator's screen-space support-force convention.
    _imu_data.accelX = -data.acc.y / AccelScale;
    _imu_data.accelY = data.acc.x / AccelScale;
    _imu_data.accelZ = -data.acc.z / AccelScale;
    _imu_data.gyroX  = -data.gyr.y / GyroScale;
    _imu_data.gyroY  = data.gyr.x / GyroScale;
    _imu_data.gyroZ  = -data.gyr.z / GyroScale;
    return true;
}

bool Hal::setStepCounting(bool enabled)
{
    if (!imu_ready || enabled == counting_steps) {
        return imu_ready;
    }
    // Its features are changed only while it is awake.
    bool done = bmi2_set_adv_power_save(BMI2_DISABLE, &imu) == BMI2_OK &&
                (enabled ? bmi270_sensor_enable(StepsOnly.data(), StepsOnly.size(), &imu)
                         : bmi270_sensor_disable(StepsOnly.data(), StepsOnly.size(), &imu)) == BMI2_OK;
    if (done) {
        counting_steps = enabled;
    }
    if (!imu_awake) {
        done = restImu() && done;
    }
    ESP_LOGI(Tag, "step counter %s%s", enabled ? "on" : "off", done ? "" : ", failed");
    return done;
}

std::optional<std::uint32_t> Hal::stepCount()
{
    if (!imu_ready || !counting_steps) {
        return std::nullopt;
    }
    if (!imu_awake && bmi2_set_adv_power_save(BMI2_DISABLE, &imu) != BMI2_OK) {
        return std::nullopt;
    }
    bmi2_feat_sensor_data data = {};
    data.type                  = BMI2_STEP_COUNTER;
    const bool done            = bmi270_get_feature_data(&data, 1, &imu) == BMI2_OK;
    if (!imu_awake) {
        bmi2_set_adv_power_save(BMI2_ENABLE, &imu);
    }
    return done ? std::optional<std::uint32_t>(data.sens_data.step_counter_output) : std::nullopt;
}
