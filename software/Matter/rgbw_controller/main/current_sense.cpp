#include "current_sense.h"
#include "board_pins.h"

#include <esp_log.h>
#include <esp_system.h>
#include <esp_adc/adc_oneshot.h>
#include <esp_adc/adc_cali.h>
#include <esp_adc/adc_cali_scheme.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdlib.h>
#include <limits.h>
#include <algorithm>

#include <esp_matter.h>
#include <esp_matter_endpoint.h>
#include <platform/CHIPDeviceLayer.h>
#include <app-common/zap-generated/ids/Attributes.h>
#include <app-common/zap-generated/ids/Clusters.h>
#include <app/reporting/reporting.h>
#include <app/clusters/electrical-power-measurement-server/electrical-power-measurement-server.h>
#include <app/clusters/power-topology-server/power-topology-server.h>
#include <app/clusters/electrical-energy-measurement-server/ElectricalEnergyMeasurementCluster.h>
#include <app/clusters/electrical-energy-measurement-server/electrical-energy-measurement-server.h>
#include <nvs.h>
#include <memory>

using namespace esp_matter;
using namespace chip;
using namespace chip::app;
using namespace chip::app::Clusters;
using namespace chip::app::Clusters::ElectricalPowerMeasurement;
using namespace chip::app::DataModel;

static const char *TAG = "current";

/* ------------------------------------------------------------------ */
/* Power topology: no sub-endpoints                                    */
/* ------------------------------------------------------------------ */
namespace chip::app::Clusters::PowerTopology {
class RgbwPowerTopologyDelegate : public Delegate
{
public:
    CHIP_ERROR GetAvailableEndpointAtIndex(size_t, EndpointId &) override { return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED; }
    CHIP_ERROR GetActiveEndpointAtIndex(size_t, EndpointId &) override { return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED; }
};
} // namespace chip::app::Clusters::PowerTopology
static chip::app::Clusters::PowerTopology::RgbwPowerTopologyDelegate s_topology_delegate;

/* ------------------------------------------------------------------ */
/* Electrical power measurement delegate (only ActiveCurrent is live)  */
/* ------------------------------------------------------------------ */
namespace {

/* +-100 A with 1 % accuracy is plenty for a 10 mOhm / 25x sense chain (full scale ~10 A) */
const Structs::MeasurementAccuracyRangeStruct::Type kCurrentRanges[] = {
    {
        .rangeMin = 0,
        .rangeMax = 10'000, /* mA */
        .percentMax = MakeOptional(static_cast<chip::Percent100ths>(500)),
        .percentMin = MakeOptional(static_cast<chip::Percent100ths>(100)),
        .percentTypical = MakeOptional(static_cast<chip::Percent100ths>(300)),
    },
};
const Structs::MeasurementAccuracyStruct::Type kAccuracies[] = {
    {
        .measurementType = MeasurementTypeEnum::kActiveCurrent,
        .measured = true,
        .minMeasuredValue = 0,
        .maxMeasuredValue = 10'000,
        .accuracyRanges = List<const Structs::MeasurementAccuracyRangeStruct::Type>(kCurrentRanges),
    },
};

class Delegate_ : public ElectricalPowerMeasurement::Delegate
{
public:
    PowerModeEnum GetPowerMode() override { return PowerModeEnum::kDc; }
    uint8_t GetNumberOfMeasurementTypes() override { return MATTER_ARRAY_SIZE(kAccuracies); }

    CHIP_ERROR StartAccuracyRead() override { return CHIP_NO_ERROR; }
    CHIP_ERROR GetAccuracyByIndex(uint8_t i, Structs::MeasurementAccuracyStruct::Type &a) override
    {
        if (i >= MATTER_ARRAY_SIZE(kAccuracies)) {
            return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
        }
        a = kAccuracies[i];
        return CHIP_NO_ERROR;
    }
    CHIP_ERROR EndAccuracyRead() override { return CHIP_NO_ERROR; }

    CHIP_ERROR StartRangesRead() override { return CHIP_NO_ERROR; }
    CHIP_ERROR GetRangeByIndex(uint8_t, Structs::MeasurementRangeStruct::Type &) override { return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED; }
    CHIP_ERROR EndRangesRead() override { return CHIP_NO_ERROR; }

    CHIP_ERROR StartHarmonicCurrentsRead() override { return CHIP_NO_ERROR; }
    CHIP_ERROR GetHarmonicCurrentsByIndex(uint8_t, Structs::HarmonicMeasurementStruct::Type &) override { return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED; }
    CHIP_ERROR EndHarmonicCurrentsRead() override { return CHIP_NO_ERROR; }

    CHIP_ERROR StartHarmonicPhasesRead() override { return CHIP_NO_ERROR; }
    CHIP_ERROR GetHarmonicPhasesByIndex(uint8_t, Structs::HarmonicMeasurementStruct::Type &) override { return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED; }
    CHIP_ERROR EndHarmonicPhasesRead() override { return CHIP_NO_ERROR; }

    Nullable<int64_t> GetVoltage() override { return mVoltage; }
    Nullable<int64_t> GetActiveCurrent() override { return mActiveCurrent; }
    Nullable<int64_t> GetReactiveCurrent() override { return Nullable<int64_t>(); }
    Nullable<int64_t> GetApparentCurrent() override { return Nullable<int64_t>(); }
    Nullable<int64_t> GetActivePower() override { return mActivePower; }
    Nullable<int64_t> GetReactivePower() override { return Nullable<int64_t>(); }
    Nullable<int64_t> GetApparentPower() override { return Nullable<int64_t>(); }
    Nullable<int64_t> GetRMSVoltage() override { return Nullable<int64_t>(); }
    Nullable<int64_t> GetRMSCurrent() override { return Nullable<int64_t>(); }
    Nullable<int64_t> GetRMSPower() override { return Nullable<int64_t>(); }
    Nullable<int64_t> GetFrequency() override { return Nullable<int64_t>(); }
    Nullable<int64_t> GetPowerFactor() override { return Nullable<int64_t>(); }
    Nullable<int64_t> GetNeutralCurrent() override { return Nullable<int64_t>(); }

    /* must be called with the CHIP stack lock held */
    void SetMeasurements(int64_t mA, int64_t mV, int64_t mW)
    {
        mActiveCurrent = Nullable<int64_t>(mA);
        mVoltage = Nullable<int64_t>(mV);
        mActivePower = Nullable<int64_t>(mW);
        MatterReportingAttributeChangeCallback(mEndpointId, ElectricalPowerMeasurement::Id, Attributes::ActiveCurrent::Id);
        MatterReportingAttributeChangeCallback(mEndpointId, ElectricalPowerMeasurement::Id, Attributes::Voltage::Id);
        MatterReportingAttributeChangeCallback(mEndpointId, ElectricalPowerMeasurement::Id, Attributes::ActivePower::Id);
    }
    void SetEndpoint(EndpointId ep) { mEndpointId = ep; }

private:
    Nullable<int64_t> mActiveCurrent;
    Nullable<int64_t> mVoltage;
    Nullable<int64_t> mActivePower;
    EndpointId mEndpointId = kInvalidEndpointId;
};

class Instance_ : public Instance
{
public:
    Instance_(EndpointId ep, Delegate_ &d)
        : Instance(ep, d, BitMask<Feature, uint32_t>(Feature::kDirectCurrent),
                   BitMask<OptionalAttributes, uint32_t>(OptionalAttributes::kOptionalAttributeActiveCurrent,
                                                         OptionalAttributes::kOptionalAttributeVoltage))
    {
    }
};

Delegate_ *s_delegate;
Instance_ *s_instance;
uint16_t s_endpoint;

/* ADC */
adc_oneshot_unit_handle_t s_adc;
adc_cali_handle_t s_cali, s_cali_vin;
bool s_cali_ok, s_cali_vin_ok;
bool s_adc_ready;
int s_offset_mv = CONFIG_RGBW_CURRENT_OFFSET_MV;

esp_err_t adc_setup()
{
    if (s_adc_ready) {
        return ESP_OK;
    }
    adc_oneshot_unit_init_cfg_t ucfg = {};
    ucfg.unit_id = ADC_CURRENT_UNIT;
    esp_err_t err = adc_oneshot_new_unit(&ucfg, &s_adc);
    if (err != ESP_OK) {
        return err;
    }
    adc_oneshot_chan_cfg_t ccfg = {};
    ccfg.atten = ADC_ATTEN_DB_12;
    ccfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    err = adc_oneshot_config_channel(s_adc, ADC_CURRENT_CH, &ccfg);
    if (err != ESP_OK) {
        return err;
    }
    adc_cali_curve_fitting_config_t cali = {};
    cali.unit_id = ADC_CURRENT_UNIT;
    cali.chan = ADC_CURRENT_CH;
    cali.atten = ADC_ATTEN_DB_12;
    cali.bitwidth = ADC_BITWIDTH_DEFAULT;
    s_cali_ok = (adc_cali_create_scheme_curve_fitting(&cali, &s_cali) == ESP_OK);
    ESP_LOGI(TAG, "ADC calibration %s", s_cali_ok ? "enabled" : "NOT available (using rough estimate)");

    /* supply voltage divider channel */
    err = adc_oneshot_config_channel(s_adc, ADC_VIN_CH, &ccfg);
    if (err != ESP_OK) {
        return err;
    }
    cali.chan = ADC_VIN_CH;
    s_cali_vin_ok = (adc_cali_create_scheme_curve_fitting(&cali, &s_cali_vin) == ESP_OK);
    s_adc_ready = true;
    return ESP_OK;
}

/* averaged ADC voltage in mV */
int read_mv(adc_channel_t ch, adc_cali_handle_t cal, bool cal_ok)
{
    const int N = 32;
    int sum = 0, n = 0;
    for (int i = 0; i < N; i++) {
        int raw = 0;
        if (adc_oneshot_read(s_adc, ch, &raw) == ESP_OK) {
            sum += raw;
            n++;
        }
    }
    if (n == 0) {
        return -1;
    }
    int raw = sum / n;
    int mv = 0;
    if (cal_ok && adc_cali_raw_to_voltage(cal, raw, &mv) == ESP_OK) {
        return mv;
    }
    return raw * 2500 / 4095; /* rough fallback for 12 dB */
}

/* ---- cumulative energy (imported), kept in microjoule = mW * ms, saved to NVS ---- */
namespace EEM = chip::app::Clusters::ElectricalEnergyMeasurement;
std::unique_ptr<EEM::ElectricalEnergyMeasurementAttrAccess> s_eem;
int64_t s_energy_uj;
const char *kNvsNs = "rgbw";
const int64_t kUjPerMwh = 3'600'000; /* 1 mWh = 3.6 J */

void energy_load()
{
    nvs_handle_t h;
    if (nvs_open(kNvsNs, NVS_READONLY, &h) == ESP_OK) {
        uint64_t v = 0;
        if (nvs_get_u64(h, "energy_uj", &v) == ESP_OK) {
            s_energy_uj = (int64_t)v;
        }
        nvs_close(h);
    }
    ESP_LOGI(TAG, "energy counter restored: %lld mWh", (long long)(s_energy_uj / kUjPerMwh));
}

void energy_save()
{
    nvs_handle_t h;
    if (nvs_open(kNvsNs, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u64(h, "energy_uj", (uint64_t)s_energy_uj);
        nvs_commit(h);
        nvs_close(h);
    }
}

/* needs the CHIP stack lock */
void energy_report(int64_t mwh)
{
    EEM::Structs::EnergyMeasurementStruct::Type e{};
    e.energy = mwh;
    Optional<EEM::Structs::EnergyMeasurementStruct::Type> imported(e);
    Optional<EEM::Structs::EnergyMeasurementStruct::Type> none;
    EEM::NotifyCumulativeEnergyMeasured(s_endpoint, imported, none);
    MatterReportingAttributeChangeCallback(s_endpoint, EEM::Id, EEM::Attributes::CumulativeEnergyImported::Id);
}

void sample_task(void *)
{
    int64_t last_ma = -1000000, last_mv = -1000000, last_reported_mwh = -1;
    TickType_t now = xTaskGetTickCount();
    TickType_t last_tick = now, last_report_tick = 0, last_save_tick = now, last_energy_tick = now;
    bool dirty = false;
    while (true) {
        int mv = read_mv(ADC_CURRENT_CH, s_cali, s_cali_ok);
        int vin_pin = read_mv(ADC_VIN_CH, s_cali_vin, s_cali_vin_ok);
        now = xTaskGetTickCount();
        int64_t dt_ms = (int64_t)(now - last_tick) * portTICK_PERIOD_MS;
        last_tick = now;
        if (mv >= 0 && vin_pin >= 0) {
            int mv_corr = mv - s_offset_mv;
            if (mv_corr < 0) {
                mv_corr = 0;
            }
            /* I[mA] = U[mV] * 1000 / (gain * R[mOhm]) */
            int64_t ma = (int64_t)mv_corr * 1000 / (CONFIG_RGBW_INA_GAIN * CONFIG_RGBW_SHUNT_MILLIOHM);
            /* supply voltage in mV from the divider */
            int64_t vin_mv = (int64_t)vin_pin * (CONFIG_RGBW_VIN_R_TOP_OHM + CONFIG_RGBW_VIN_R_BOTTOM_OHM) /
                             CONFIG_RGBW_VIN_R_BOTTOM_OHM;
            int64_t mw = vin_mv * ma / 1000; /* mV * mA = uW */
            s_energy_uj += mw * dt_ms;       /* mW * ms = uJ */
            dirty = true;

            bool changed = llabs(ma - last_ma) >= CONFIG_RGBW_CURRENT_DEADBAND_MA ||
                           llabs(vin_mv - last_mv) >= CONFIG_RGBW_VIN_DEADBAND_MV;
            bool refresh = (now - last_report_tick) > pdMS_TO_TICKS(30000);
            if (changed || refresh) {
                last_ma = ma;
                last_mv = vin_mv;
                last_report_tick = now;
                ESP_LOGI(TAG, "%d mV -> %lld mA, supply %lld mV, %lld mW", mv, (long long)ma, (long long)vin_mv,
                         (long long)mw);
                chip::DeviceLayer::PlatformMgr().LockChipStack();
                s_delegate->SetMeasurements(ma, vin_mv, mw);
                chip::DeviceLayer::PlatformMgr().UnlockChipStack();
            }
        }
        /* energy: report to Matter at most every 30 s, save to flash every N minutes */
        int64_t mwh = s_energy_uj / kUjPerMwh;
        if (mwh != last_reported_mwh && (now - last_energy_tick) >= pdMS_TO_TICKS(30000)) {
            last_reported_mwh = mwh;
            last_energy_tick = now;
            chip::DeviceLayer::PlatformMgr().LockChipStack();
            energy_report(mwh);
            chip::DeviceLayer::PlatformMgr().UnlockChipStack();
        }
        if (dirty && (now - last_save_tick) >= pdMS_TO_TICKS(60000u * CONFIG_RGBW_ENERGY_SAVE_MIN)) {
            last_save_tick = now;
            dirty = false;
            energy_save();
        }
        vTaskDelay(pdMS_TO_TICKS(CONFIG_RGBW_CURRENT_SAMPLE_MS));
    }
}
} // namespace

uint16_t current_sense_create_endpoint(void *node)
{
    endpoint::electrical_sensor::config_t cfg;
    /* endpoint::electrical_sensor::create() already adds the node_topology feature */
    cfg.power_topology.delegate = &s_topology_delegate;
    cfg.electrical_power_measurement.feature_flags = cluster::electrical_power_measurement::feature::direct_current::get_id();
    endpoint_t *ep = endpoint::electrical_sensor::create((node_t *)node, &cfg, ENDPOINT_FLAG_NONE, nullptr);
    if (!ep) {
        ESP_LOGE(TAG, "electrical sensor endpoint creation failed");
        return 0;
    }
    cluster_t *power = cluster::get(ep, ElectricalPowerMeasurement::Id);
    if (power) {
        cluster::electrical_power_measurement::attribute::create_active_current(power, nullable<int64_t>());
        cluster::electrical_power_measurement::attribute::create_voltage(power, nullable<int64_t>());
    }
    /* cumulative imported energy (mWh) -> shown by Home Assistant as an energy sensor */
    cluster::electrical_energy_measurement::config_t eem_cfg;
    eem_cfg.feature_flags = cluster::electrical_energy_measurement::feature::imported_energy::get_id() |
                            cluster::electrical_energy_measurement::feature::cumulative_energy::get_id();
    if (!cluster::electrical_energy_measurement::create(ep, &eem_cfg, CLUSTER_FLAG_SERVER)) {
        ESP_LOGE(TAG, "electrical energy measurement cluster creation failed");
    }
    s_endpoint = endpoint::get_id(ep);
    return s_endpoint;
}

static void init_cluster_work(intptr_t)
{
    s_delegate = new Delegate_();
    s_delegate->SetEndpoint(s_endpoint);
    s_instance = new Instance_(s_endpoint, *s_delegate);
    CHIP_ERROR err = s_instance->Init();
    if (err != CHIP_NO_ERROR) {
        ESP_LOGE(TAG, "ElectricalPowerMeasurement init failed: %" CHIP_ERROR_FORMAT, err.Format());
        return;
    }

    /* electrical energy measurement: imported + cumulative */
    s_eem = std::make_unique<EEM::ElectricalEnergyMeasurementAttrAccess>(
        BitMask<EEM::Feature>(EEM::Feature::kImportedEnergy, EEM::Feature::kCumulativeEnergy),
        BitMask<EEM::OptionalAttributes>());
    err = s_eem->Init();
    if (err != CHIP_NO_ERROR) {
        ESP_LOGE(TAG, "ElectricalEnergyMeasurement init failed: %" CHIP_ERROR_FORMAT, err.Format());
    } else {
        static const Structs::MeasurementAccuracyRangeStruct::Type kEnergyRanges[] = {
            {
                .rangeMin = 0,
                .rangeMax = 1'000'000'000'000LL, /* mWh */
                .percentMax = MakeOptional(static_cast<chip::Percent100ths>(500)),
                .percentMin = MakeOptional(static_cast<chip::Percent100ths>(100)),
                .percentTypical = MakeOptional(static_cast<chip::Percent100ths>(300)),
            },
        };
        static const Structs::MeasurementAccuracyStruct::Type kEnergyAccuracy = {
            .measurementType = MeasurementTypeEnum::kElectricalEnergy,
            .measured = true,
            .minMeasuredValue = 0,
            .maxMeasuredValue = 1'000'000'000'000LL,
            .accuracyRanges = List<const Structs::MeasurementAccuracyRangeStruct::Type>(kEnergyRanges),
        };
        EEM::SetMeasurementAccuracy(s_endpoint, kEnergyAccuracy);
        energy_report(s_energy_uj / kUjPerMwh);
    }
    xTaskCreate(sample_task, "current", 6144, nullptr, 3, nullptr);
}

esp_err_t current_sense_calibrate_offset(void)
{
    esp_err_t err = adc_setup();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ADC setup failed: %s", esp_err_to_name(err));
        return err;
    }
#if CONFIG_RGBW_CURRENT_AUTO_OFFSET
    /* ~0.4 s: 12 averages of 32 samples; the first one is dropped (ADC settling) */
    int sum = 0, n = 0, lo = INT_MAX, hi = INT_MIN;
    for (int i = 0; i < 13; i++) {
        int mv = read_mv(ADC_CURRENT_CH, s_cali, s_cali_ok);
        vTaskDelay(pdMS_TO_TICKS(30));
        if (i == 0 || mv < 0) {
            continue;
        }
        sum += mv;
        n++;
        lo = std::min(lo, mv);
        hi = std::max(hi, mv);
    }
    if (n == 0) {
        ESP_LOGW(TAG, "offset measurement failed, using fixed %d mV", CONFIG_RGBW_CURRENT_OFFSET_MV);
        return ESP_OK;
    }
    int offset = sum / n;
    if (offset > CONFIG_RGBW_CURRENT_AUTO_OFFSET_MAX_MV) {
        ESP_LOGW(TAG, "offset %d mV too large (max %d), using fixed %d mV", offset,
                 CONFIG_RGBW_CURRENT_AUTO_OFFSET_MAX_MV, CONFIG_RGBW_CURRENT_OFFSET_MV);
        return ESP_OK;
    }
    s_offset_mv = offset;
    ESP_LOGI(TAG, "zero-current offset: %d mV (spread %d..%d mV, %d samples)", offset, lo, hi, n);
#else
    ESP_LOGI(TAG, "fixed zero-current offset: %d mV", s_offset_mv);
#endif
    return ESP_OK;
}

esp_err_t current_sense_start(uint16_t endpoint_id)
{
    s_endpoint = endpoint_id;
    esp_err_t err = adc_setup();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ADC setup failed: %s", esp_err_to_name(err));
        return err;
    }
    energy_load();
    /* keep the counter across reboot switch, OTA and other software restarts */
    esp_register_shutdown_handler(energy_save);
    chip::DeviceLayer::PlatformMgr().ScheduleWork(init_cluster_work, 0);
    return ESP_OK;
}
