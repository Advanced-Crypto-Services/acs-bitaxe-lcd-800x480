#include "fixture.h"
#include "BAP.h"
#include "mempoolAPI.h"
#include "WiFi.h"
#include "cJSON.h"
#include <cstdio>
#include <cstring>
#include <string>

void sim_nvs_set_str(const char* nsKey, const char* v);
void sim_nvs_set_u32(const char* nsKey, uint32_t v);

bool simSlotHaveResult = false;
int simSlotResult[3] = { 0, 0, 0 };

namespace {
std::string readFile(const char* path) {
    std::string out;
    FILE* f = fopen(path, "rb");
    if (!f) return out;
    char buf[4096]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}
std::string dirOf(const std::string& p) {
    size_t s = p.find_last_of('/');
    return s == std::string::npos ? "." : p.substr(0, s);
}
void str(cJSON* o, const char* key, char* dst, size_t n) {
    cJSON* v = cJSON_GetObjectItemCaseSensitive(o, key);
    if (cJSON_IsString(v)) { strncpy(dst, v->valuestring, n - 1); dst[n - 1] = '\0'; }
}
template <typename T> void num(cJSON* o, const char* key, T& dst) {
    cJSON* v = cJSON_GetObjectItemCaseSensitive(o, key);
    if (cJSON_IsNumber(v)) dst = (T)v->valuedouble;
    else if (cJSON_IsBool(v)) dst = (T)cJSON_IsTrue(v);
}
// Sets a mempool value and its matching "...Valid" flag.
template <typename T> void mp(cJSON* o, const char* key, T& dst, bool& valid) {
    cJSON* v = cJSON_GetObjectItemCaseSensitive(o, key);
    if (cJSON_IsNumber(v)) { dst = (T)v->valuedouble; valid = true; }
}

void apply(cJSON* root, FixtureTime* t) {
    if (cJSON* v = cJSON_GetObjectItemCaseSensitive(root, "time")) {
        if (cJSON_IsString(v) && sscanf(v->valuestring, "%d-%d-%dT%d:%d:%d", &t->year, &t->month,
                                        &t->day, &t->hour, &t->minute, &t->second) >= 5)
            t->fixed = true;
        else if (cJSON_IsNull(v) || (cJSON_IsString(v) && !strcmp(v->valuestring, "host")))
            t->fixed = false;
    }
    if (cJSON* w = cJSON_GetObjectItemCaseSensitive(root, "wifi")) {
        num(w, "connected", simWifi.connected);
        str(w, "ssid", simWifi.ssid, sizeof simWifi.ssid);
        str(w, "ip", simWifi.ip, sizeof simWifi.ip);
        if (cJSON* scan = cJSON_GetObjectItemCaseSensitive(w, "scan")) {
            simWifi.scanCount = 0;
            cJSON* it;
            cJSON_ArrayForEach(it, scan) {
                if (simWifi.scanCount >= 8) break;
                str(it, "ssid", simWifi.scanSsid[simWifi.scanCount], 33);
                num(it, "rssi", simWifi.scanRssi[simWifi.scanCount]);
                simWifi.scanCount++;
            }
        }
    }
    if (cJSON* f = cJSON_GetObjectItemCaseSensitive(root, "flags")) {
        num(f, "startupDone", specialRegisters.startupDone);
        num(f, "overheatMode", specialRegisters.overheatMode);
        num(f, "foundBlock", specialRegisters.foundBlock);
        // The overlays read the "confirmed" flags that BAP.cpp sets on receipt.
        confirmedOverheatMode = specialRegisters.overheatMode != 0;
        confirmedFoundBlock = specialRegisters.foundBlock != 0;
    }
    if (cJSON* n = cJSON_GetObjectItemCaseSensitive(root, "network")) {
        auto& d = IncomingData.network;
        str(n, "ssid", d.ssid, sizeof d.ssid);
        str(n, "ipAddress", d.ipAddress, sizeof d.ipAddress);
        str(n, "wifiStatus", d.wifiStatus, sizeof d.wifiStatus);
        str(n, "poolUrl", d.poolUrl, sizeof d.poolUrl);
        str(n, "fallbackUrl", d.fallbackUrl, sizeof d.fallbackUrl);
        num(n, "poolPort", d.poolPort);
        num(n, "fallbackPort", d.fallbackPort);
    }
    if (cJSON* m = cJSON_GetObjectItemCaseSensitive(root, "mining")) {
        auto& d = IncomingData.mining;
        num(m, "hashrate", d.hashrate);
        num(m, "historicalHashrate", d.historicalHashrate);
        num(m, "efficiency", d.efficiency);
        str(m, "bestDiff", d.bestDiff, sizeof d.bestDiff);
        str(m, "sessionDiff", d.sessionDiff, sizeof d.sessionDiff);
        num(m, "shares", d.shares);
        num(m, "acceptedShares", d.acceptedShares);
        num(m, "rejectedShares", d.rejectedShares);
        num(m, "rejectRatePercent", d.rejectRatePercent);
    }
    if (cJSON* m = cJSON_GetObjectItemCaseSensitive(root, "monitoring")) {
        auto& d = IncomingData.monitoring;
        if (cJSON* temps = cJSON_GetObjectItemCaseSensitive(m, "temperatures")) {
            int i = 0; cJSON* it;
            cJSON_ArrayForEach(it, temps) if (i < 8 && cJSON_IsNumber(it)) d.temperatures[i++] = (float)it->valuedouble;
        }
        num(m, "asicFrequency", d.asicFrequency);
        num(m, "fanSpeed", d.fanSpeed);
        num(m, "fanSpeedPercent", d.fanSpeedPercent);
        if (cJSON* p = cJSON_GetObjectItemCaseSensitive(m, "powerStats")) {
            num(p, "voltage", d.powerStats.voltage);
            num(p, "current", d.powerStats.current);
            num(p, "power", d.powerStats.power);
            num(p, "domainVoltage", d.powerStats.domainVoltage);
        }
        num(m, "asicInfo", d.asicInfo);
        num(m, "uptime", d.uptime);
        num(m, "targetDomainVoltage", d.targetDomainVoltage);
        num(m, "vregTemp", d.vregTemp);
    }
    if (cJSON* s = cJSON_GetObjectItemCaseSensitive(root, "status")) {
        auto& d = IncomingData.status;
        num(s, "flags", d.flags);
        str(s, "deviceInfo", d.deviceInfo, sizeof d.deviceInfo);
        str(s, "boardInfo", d.boardInfo, sizeof d.boardInfo);
        str(s, "theme", d.theme, sizeof d.theme);
        str(s, "preset", d.preset, sizeof d.preset);
        str(s, "serialNumber", d.serialNumber, sizeof d.serialNumber);
        str(s, "chipModel", d.chipModel, sizeof d.chipModel);
        str(s, "firmwareVersion", d.firmwareVersion, sizeof d.firmwareVersion);
    }
    if (cJSON* a = cJSON_GetObjectItemCaseSensitive(root, "api")) {
        auto& d = IncomingData.api;
        num(a, "btcPriceUSD", d.btcPriceUSD);
        num(a, "networkHashrate", d.networkHashrate);
        num(a, "networkDifficulty", d.networkDifficulty);
        num(a, "blockHeight", d.blockHeight);
        num(a, "difficultyProgressPercent", d.difficultyProgressPercent);
        num(a, "difficultyChangePercent", d.difficultyChangePercent);
        num(a, "remainingBlocksToDifficultyAdjustment", d.remainingBlocksToDifficultyAdjustment);
        num(a, "remainingTimeToDifficultyAdjustment", d.remainingTimeToDifficultyAdjustment);
        num(a, "fastestFee", d.fastestFee);
        num(a, "halfHourFee", d.halfHourFee);
        num(a, "hourFee", d.hourFee);
        num(a, "economyFee", d.economyFee);
        num(a, "minimumFee", d.minimumFee);
    }
    if (cJSON* a = cJSON_GetObjectItemCaseSensitive(root, "mempool")) {
        auto& d = MEMPOOL_STATE;
        mp(a, "priceUSD", d.priceUSD, d.priceValid);
        mp(a, "priceEUR", d.priceEUR, d.priceEURValid);
        mp(a, "priceCAD", d.priceCAD, d.priceCADValid);
        mp(a, "networkHashrate", d.networkHashrate, d.networkHashrateValid);
        mp(a, "networkDifficulty", d.networkDifficulty, d.networkDifficultyValid);
        mp(a, "blockHeight", d.blockHeight, d.blockHeightValid);
        mp(a, "difficultyProgressPercent", d.difficultyProgressPercent, d.difficultyProgressPercentValid);
        mp(a, "difficultyChangePercent", d.difficultyChangePercent, d.difficultyChangePercentValid);
        mp(a, "remainingBlocksToDifficultyAdjustment", d.remainingBlocksToDifficultyAdjustment, d.remainingBlocksToDifficultyAdjustmentValid);
        mp(a, "remainingTimeToDifficultyAdjustment", d.remainingTimeToDifficultyAdjustment, d.remainingTimeToDifficultyAdjustmentValid);
        mp(a, "fastestFee", d.fastestFee, d.fastestFeeValid);
        mp(a, "halfHourFee", d.halfHourFee, d.halfHourFeeValid);
        mp(a, "hourFee", d.hourFee, d.hourFeeValid);
        mp(a, "economyFee", d.economyFee, d.economyFeeValid);
        mp(a, "minimumFee", d.minimumFee, d.minimumFeeValid);
    }
    if (cJSON* sl = cJSON_GetObjectItemCaseSensitive(root, "slots")) {
        cJSON* r = cJSON_GetObjectItemCaseSensitive(sl, "result");
        if (cJSON_IsArray(r) && cJSON_GetArraySize(r) == 3) {
            for (int i = 0; i < 3; ++i)
                simSlotResult[i] = cJSON_GetArrayItem(r, i)->valueint;
            simSlotHaveResult = true;
        }
    }
    // NVS entries use "namespace/key", e.g. "uiThemes/themePreset".
    if (cJSON* n = cJSON_GetObjectItemCaseSensitive(root, "nvs")) {
        for (cJSON* it = n->child; it; it = it->next) {
            if (cJSON_IsString(it)) sim_nvs_set_str(it->string, it->valuestring);
            else if (cJSON_IsNumber(it)) sim_nvs_set_u32(it->string, (uint32_t)it->valuedouble);
        }
    }
}
}  // namespace

bool fixture_load(const char* path, FixtureTime* t) {
    std::string txt = readFile(path);
    if (txt.empty()) { fprintf(stderr, "[sim] cannot read fixture %s\n", path); return false; }
    cJSON* root = cJSON_Parse(txt.c_str());
    if (!root) { fprintf(stderr, "[sim] invalid JSON in %s near: %.40s\n", path, cJSON_GetErrorPtr()); return false; }
    // "extends": "default.json" loads a base fixture first (path relative to this file).
    if (cJSON* base = cJSON_GetObjectItemCaseSensitive(root, "extends"); cJSON_IsString(base)) {
        std::string basePath = dirOf(path) + "/" + base->valuestring;
        if (!fixture_load(basePath.c_str(), t)) { cJSON_Delete(root); return false; }
    }
    apply(root, t);
    cJSON_Delete(root);
    return true;
}
