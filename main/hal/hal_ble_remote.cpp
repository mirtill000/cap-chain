/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "ble_remote_reports.h"
#include "hal_internal.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <esp_log.h>
#include <host/ble_hs.h>
#include <host/util/util.h>
#include <services/gap/ble_svc_gap.h>
#include <services/gatt/ble_svc_gatt.h>
#include <vector>

extern "C" void ble_store_config_init(void);

namespace {

constexpr char Tag[]               = "HAL-BLE-REMOTE";
constexpr char DeviceName[]        = "Captain";
constexpr std::uint16_t HidService = 0x1812;
constexpr std::uint16_t Appearance = 0x03C0;
constexpr int MaximumBonds         = CONFIG_BT_NIMBLE_MAX_BONDS;
constexpr int ReleaseAttempts      = 40;

// HID 1.11, no country, normally connectable.
constexpr std::uint8_t HidInformation[] = {0x11, 0x01, 0x00, 0x02};
// Espressif as assigned by the Bluetooth SIG, product 1, version 1.0.0.
constexpr std::uint8_t PnpId[] = {0x01, 0xE5, 0x02, 0x01, 0x00, 0x00, 0x01};

enum class Value : std::uintptr_t {
    HidInformation,
    ReportMap,
    ControlPoint,
    KeyboardReport,
    MediaReport,
    KeyboardReference,
    MediaReference,
    Battery,
    PnpId,
};

bool active = false;
std::atomic<std::uint16_t> connection{BLE_HS_CONN_HANDLE_NONE};
// Encrypted, and with a device allowed to use the remote.
std::atomic<bool> connected{false};
std::atomic<bool> stopping{false};
std::atomic<bool> pairing{false};
std::atomic<std::uint8_t> battery{100};
std::uint8_t own_address_type = 0;
std::uint16_t keyboard_handle = 0;
std::uint16_t media_handle    = 0;
// Only used by the host task.
std::vector<ble_addr_t> known;

void advertise();

int append(os_mbuf* buffer, const void* data, std::size_t size)
{
    return os_mbuf_append(buffer, data, static_cast<std::uint16_t>(size)) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

int onAccess(std::uint16_t, std::uint16_t, ble_gatt_access_ctxt* context, void* argument)
{
    if (context->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        // Suspend and resume, of no use here.
        return 0;
    }
    constexpr std::uint8_t Empty[8] = {};
    // Report identifier and type: 1 is input.
    constexpr std::uint8_t KeyboardReference[] = {KeyboardReport, 1};
    constexpr std::uint8_t MediaReference[]    = {MediaReport, 1};
    switch (static_cast<Value>(reinterpret_cast<std::uintptr_t>(argument))) {
        case Value::HidInformation:
            return append(context->om, HidInformation, sizeof(HidInformation));
        case Value::ReportMap:
            return append(context->om, ReportMap, sizeof(ReportMap));
        case Value::KeyboardReport:
            return append(context->om, Empty, 8);
        case Value::MediaReport:
            return append(context->om, Empty, 2);
        case Value::KeyboardReference:
            return append(context->om, KeyboardReference, sizeof(KeyboardReference));
        case Value::MediaReference:
            return append(context->om, MediaReference, sizeof(MediaReference));
        case Value::Battery: {
            const std::uint8_t level = battery;
            return append(context->om, &level, 1);
        }
        case Value::PnpId:
            return append(context->om, PnpId, sizeof(PnpId));
        default:
            return BLE_ATT_ERR_UNLIKELY;
    }
}

void* argumentOf(Value value)
{
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(value));
}

const ble_uuid_t* uuidOf(std::uint16_t value)
{
    // Kept for as long as the services: one object for each identifier in use.
    static std::array<ble_uuid16_t, 16> uuids{};
    static std::size_t count = 0;
    for (std::size_t index = 0; index < count; ++index) {
        if (uuids[index].value == value) {
            return &uuids[index].u;
        }
    }
    auto& uuid  = uuids[count++];
    uuid.u.type = BLE_UUID_TYPE_16;
    uuid.value  = value;
    return &uuid.u;
}

ble_gatt_chr_def characteristic(std::uint16_t uuid, Value value, std::uint16_t flags)
{
    ble_gatt_chr_def result = {};
    result.uuid             = uuidOf(uuid);
    result.access_cb        = onAccess;
    result.arg              = argumentOf(value);
    result.flags            = flags;
    return result;
}

ble_gatt_dsc_def reference(Value value)
{
    ble_gatt_dsc_def result = {};
    result.uuid             = uuidOf(0x2908);
    result.att_flags        = BLE_ATT_F_READ | BLE_ATT_F_READ_ENC;
    result.access_cb        = onAccess;
    result.arg              = argumentOf(value);
    return result;
}

const ble_gatt_svc_def* services()
{
    constexpr std::uint16_t Read   = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC;
    constexpr std::uint16_t Report = Read | BLE_GATT_CHR_F_NOTIFY;
    constexpr std::uint16_t Write  = BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_WRITE_ENC;

    static ble_gatt_dsc_def keyboard_descriptors[] = {reference(Value::KeyboardReference), {}};
    static ble_gatt_dsc_def media_descriptors[]    = {reference(Value::MediaReference), {}};
    static ble_gatt_chr_def hid[]                  = {
        characteristic(0x2A4A, Value::HidInformation, Read), characteristic(0x2A4B, Value::ReportMap, Read),
        characteristic(0x2A4C, Value::ControlPoint, Write),  characteristic(0x2A4D, Value::KeyboardReport, Report),
        characteristic(0x2A4D, Value::MediaReport, Report),  {},
    };
    hid[3].descriptors                      = keyboard_descriptors;
    hid[3].val_handle                       = &keyboard_handle;
    hid[4].descriptors                      = media_descriptors;
    hid[4].val_handle                       = &media_handle;
    static ble_gatt_chr_def battery_level[] = {characteristic(0x2A19, Value::Battery, Read), {}};
    static ble_gatt_chr_def information[]   = {characteristic(0x2A50, Value::PnpId, Read), {}};

    static ble_gatt_svc_def list[4] = {};
    list[0].type                    = BLE_GATT_SVC_TYPE_PRIMARY;
    list[0].uuid                    = uuidOf(HidService);
    list[0].characteristics         = hid;
    list[1].type                    = BLE_GATT_SVC_TYPE_PRIMARY;
    list[1].uuid                    = uuidOf(0x180F);
    list[1].characteristics         = battery_level;
    list[2].type                    = BLE_GATT_SVC_TYPE_PRIMARY;
    list[2].uuid                    = uuidOf(0x180A);
    list[2].characteristics         = information;
    return list;
}

void readKnown()
{
    known.assign(MaximumBonds, {});
    int count = 0;
    if (ble_store_util_bonded_peers(known.data(), &count, MaximumBonds) != 0) {
        count = 0;
    }
    known.resize(static_cast<std::size_t>(count));
}

bool isKnown(const ble_addr_t& address)
{
    return std::any_of(known.begin(), known.end(),
                       [&address](const ble_addr_t& other) { return ble_addr_cmp(&other, &address) == 0; });
}

void onEncrypted(std::uint16_t handle, int status)
{
    ble_gap_conn_desc description = {};
    if (ble_gap_conn_find(handle, &description) != 0) {
        return;
    }
    if (status != 0 || !description.sec_state.encrypted) {
        ESP_LOGW(Tag, "not paired: %d", status);
        ble_gap_terminate(handle, BLE_ERR_REM_USER_CONN_TERM);
        return;
    }
    if (!isKnown(description.peer_id_addr)) {
        if (!pairing) {
            ESP_LOGW(Tag, "unknown device refused");
            ble_gap_terminate(handle, BLE_ERR_REM_USER_CONN_TERM);
            ble_store_util_delete_peer(&description.peer_id_addr);
            return;
        }
        pairing = false;
        known.push_back(description.peer_id_addr);
    }
    connected = true;
    ESP_LOGI(Tag, "connected");
}

int onGapEvent(ble_gap_event* event, void*)
{
    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status != 0) {
                advertise();
                break;
            }
            connection = event->connect.conn_handle;
            // Makes the phone ask to pair, or use the keys it has.
            ble_gap_security_initiate(event->connect.conn_handle);
            break;
        case BLE_GAP_EVENT_DISCONNECT:
            connected  = false;
            connection = BLE_HS_CONN_HANDLE_NONE;
            ESP_LOGI(Tag, "disconnected: %d", event->disconnect.reason);
            advertise();
            break;
        case BLE_GAP_EVENT_ADV_COMPLETE:
            advertise();
            break;
        case BLE_GAP_EVENT_ENC_CHANGE:
            onEncrypted(event->enc_change.conn_handle, event->enc_change.status);
            break;
        case BLE_GAP_EVENT_REPEAT_PAIRING: {
            // The other device lost its keys.
            ble_gap_conn_desc description = {};
            if (!pairing || ble_gap_conn_find(event->repeat_pairing.conn_handle, &description) != 0) {
                return BLE_GAP_REPEAT_PAIRING_IGNORE;
            }
            ble_store_util_delete_peer(&description.peer_id_addr);
            return BLE_GAP_REPEAT_PAIRING_RETRY;
        }
        default:
            break;
    }
    return 0;
}

void advertise()
{
    if (stopping || connection != BLE_HS_CONN_HANDLE_NONE) {
        return;
    }
    ble_uuid16_t service         = {};
    service.u.type               = BLE_UUID_TYPE_16;
    service.value                = HidService;
    ble_hs_adv_fields fields     = {};
    fields.flags                 = BLE_HS_ADV_F_BREDR_UNSUP | (pairing ? BLE_HS_ADV_F_DISC_GEN : 0);
    fields.uuids16               = &service;
    fields.num_uuids16           = 1;
    fields.uuids16_is_complete   = 1;
    fields.appearance            = Appearance;
    fields.appearance_is_present = 1;
    fields.name                  = reinterpret_cast<const std::uint8_t*>(DeviceName);
    fields.name_len              = sizeof(DeviceName) - 1;
    fields.name_is_complete      = 1;

    ble_gap_adv_params params = {};
    params.conn_mode          = BLE_GAP_CONN_MODE_UND;
    params.disc_mode          = pairing ? BLE_GAP_DISC_MODE_GEN : BLE_GAP_DISC_MODE_NON;
    params.itvl_min           = BLE_GAP_ADV_ITVL_MS(30);
    params.itvl_max           = BLE_GAP_ADV_ITVL_MS(50);
    int result                = ble_gap_adv_set_fields(&fields);
    if (result == 0) {
        result = ble_gap_adv_start(own_address_type, nullptr, BLE_HS_FOREVER, &params, onGapEvent, nullptr);
    }
    if (result != 0 && result != BLE_HS_EALREADY) {
        ESP_LOGE(Tag, "cannot advertise: %d", result);
    }
}

void onReady()
{
    if (ble_hs_util_ensure_addr(0) != 0 || ble_hs_id_infer_auto(0, &own_address_type) != 0) {
        ESP_LOGE(Tag, "no Bluetooth address");
        return;
    }
    readKnown();
    pairing = known.empty();
    advertise();
}

bool prepare()
{
    // Neither side can show a code: the keys are exchanged without a check by the user.
    ble_hs_cfg.sm_io_cap         = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_bonding        = 1;
    ble_hs_cfg.sm_mitm           = 0;
    ble_hs_cfg.sm_sc             = 1;
    ble_hs_cfg.sm_our_key_dist   = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.store_status_cb   = ble_store_util_status_rr;

    const ble_gatt_svc_def* list = services();
    ble_svc_gap_init();
    ble_svc_gatt_init();
    if (ble_svc_gap_device_name_set(DeviceName) != 0 || ble_svc_gap_device_appearance_set(Appearance) != 0 ||
        ble_gatts_count_cfg(list) != 0 || ble_gatts_add_svcs(list) != 0) {
        ESP_LOGE(Tag, "cannot add the services");
        return false;
    }
    ble_store_config_init();
    return true;
}

bool notify(std::uint8_t report, std::uint16_t usage)
{
    std::uint8_t data[8] = {};
    std::size_t size     = 0;
    if (report == KeyboardReport) {
        data[2] = static_cast<std::uint8_t>(usage);
        size    = 8;
    } else {
        data[0] = static_cast<std::uint8_t>(usage);
        data[1] = static_cast<std::uint8_t>(usage >> 8U);
        size    = 2;
    }
    os_mbuf* buffer = ble_hs_mbuf_from_flat(data, static_cast<std::uint16_t>(size));
    // The buffer is always taken by the call.
    return buffer != nullptr &&
           ble_gatts_notify_custom(connection, report == KeyboardReport ? keyboard_handle : media_handle, buffer) == 0;
}

}  // namespace

BleStart Hal::startBleRemote()
{
    if (active) {
        return BleStart::Started;
    }
    connection = BLE_HS_CONN_HANDLE_NONE;
    connected  = false;
    stopping   = false;
    pairing    = false;
    battery    = static_cast<std::uint8_t>(std::clamp(getBatteryLevel(), 0, 100));

    const BleStart result = hal::internal::bleStart(onReady, prepare);
    active                = result == BleStart::Started;
    return result;
}

void Hal::stopBleRemote()
{
    if (!active) {
        return;
    }
    stopping = true;
    hal::internal::bleStop();
    active    = false;
    connected = false;
    std::vector<ble_addr_t>().swap(known);
}

bool Hal::isBleRemoteConnected() const
{
    return connected;
}

void Hal::setBleRemotePairing(bool allowed)
{
    if (!active) {
        return;
    }
    pairing = allowed;
    if (allowed && connection != BLE_HS_CONN_HANDLE_NONE) {
        // Advertising starts again once the other device is gone.
        ble_gap_terminate(connection, BLE_ERR_REM_USER_CONN_TERM);
    } else if (connection == BLE_HS_CONN_HANDLE_NONE) {
        ble_gap_adv_stop();
        advertise();
    }
}

bool Hal::isBleRemotePairing() const
{
    return pairing;
}

bool Hal::sendBleKey(BleKey key)
{
    const KeyUsage usage = usageOf(key);
    if (!connected || !notify(usage.report, usage.usage)) {
        return false;
    }
    // A key must never stay down.
    for (int attempt = 0; attempt < ReleaseAttempts; ++attempt) {
        if (notify(usage.report, 0)) {
            return true;
        }
        delay(5);
    }
    ble_gap_terminate(connection, BLE_ERR_REM_USER_CONN_TERM);
    return false;
}

bool Hal::forgetBleRemotes()
{
    if (!active || ble_store_clear() != 0) {
        return false;
    }
    setBleRemotePairing(true);
    return true;
}
