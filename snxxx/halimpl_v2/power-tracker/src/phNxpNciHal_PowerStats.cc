/*
 * Copyright 2022 NXP
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <aidl/android/hardware/power/stats/BnPowerStats.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <phNxpNciHal_PowerStats.h>

#include "NfcProperties.sysprop.h"

using namespace vendor::nfc::nxp;
using ::aidl::android::hardware::power::stats::BnPowerStats;
using ::aidl::android::hardware::power::stats::Channel;
using ::aidl::android::hardware::power::stats::EnergyConsumer;
using ::aidl::android::hardware::power::stats::EnergyConsumerResult;
using ::aidl::android::hardware::power::stats::EnergyMeasurement;
using ::aidl::android::hardware::power::stats::IPowerStats;
using ::aidl::android::hardware::power::stats::PowerEntity;
using ::aidl::android::hardware::power::stats::State;
using ::aidl::android::hardware::power::stats::StateResidency;
using ::aidl::android::hardware::power::stats::StateResidencyResult;
using ::ndk::ScopedAStatus;
using std::vector;

/******************* Constants *****************************************/
const std::string kPowerStatsInstanceName =
    std::string() + IPowerStats::descriptor + "/nxp_nfc";

class NfcPowerStats : public BnPowerStats {
 public:
  NfcPowerStats() {
    PowerEntity nfcEntity;
    nfcEntity.id = 0;
    nfcEntity.name = "Nfc";

    State standbyState;
    standbyState.id = STANDBY;
    standbyState.name = "STANDBY";
    nfcEntity.states.push_back(standbyState);

    State ulpdetState;
    ulpdetState.id = ULPDET;
    ulpdetState.name = "ULPDET";
    nfcEntity.states.push_back(ulpdetState);

    State activeState;
    activeState.id = ACTIVE;
    activeState.name = "ACTIVE";
    nfcEntity.states.push_back(activeState);

    mPowerEntities.push_back(nfcEntity);
  }

  ScopedAStatus getPowerEntityInfo(vector<PowerEntity>* _aidl_return) override {
    *_aidl_return = mPowerEntities;
    return ScopedAStatus::ok();
  }

  ScopedAStatus getStateResidency(
      const vector<int32_t>& in_powerEntityIds,
      vector<StateResidencyResult>* _aidl_return) override {
    bool requestNfc = in_powerEntityIds.empty();
    for (int32_t id : in_powerEntityIds) {
      if (id == 0) {
        requestNfc = true;
        break;
      }
    }

    if (requestNfc) {
      StateResidencyResult result;
      result.id = 0;
      result.stateResidencyData.resize(MAX_STATES);

      // STANDBY
      result.stateResidencyData[STANDBY].id = STANDBY;
      result.stateResidencyData[STANDBY].totalTimeInStateMs =
          NfcProps::standbyStateTick().value_or(0) * STEP_TIME_MS;
      result.stateResidencyData[STANDBY].totalStateEntryCount =
          NfcProps::standbyStateEntryCount().value_or(0);
      result.stateResidencyData[STANDBY].lastEntryTimestampMs = 0;

      // ULPDET
      result.stateResidencyData[ULPDET].id = ULPDET;
      result.stateResidencyData[ULPDET].totalTimeInStateMs =
          NfcProps::ulpdetStateTick().value_or(0) * STEP_TIME_MS;
      result.stateResidencyData[ULPDET].totalStateEntryCount =
          NfcProps::ulpdetStateEntryCount().value_or(0);
      result.stateResidencyData[ULPDET].lastEntryTimestampMs = 0;

      // ACTIVE
      result.stateResidencyData[ACTIVE].id = ACTIVE;
      result.stateResidencyData[ACTIVE].totalTimeInStateMs =
          NfcProps::activeStateTick().value_or(0) * STEP_TIME_MS;
      result.stateResidencyData[ACTIVE].totalStateEntryCount =
          NfcProps::activeStateEntryCount().value_or(0);
      result.stateResidencyData[ACTIVE].lastEntryTimestampMs = 0;

      _aidl_return->push_back(result);
    }
    return ScopedAStatus::ok();
  }

  ScopedAStatus getEnergyConsumerInfo(
      vector<EnergyConsumer>* _aidl_return) override {
    _aidl_return->clear();
    return ScopedAStatus::ok();
  }

  ScopedAStatus getEnergyConsumed(
      const vector<int32_t>& in_energyConsumerIds,
      vector<EnergyConsumerResult>* _aidl_return) override {
    _aidl_return->clear();
    return ScopedAStatus::ok();
  }

  ScopedAStatus getEnergyMeterInfo(vector<Channel>* _aidl_return) override {
    _aidl_return->clear();
    return ScopedAStatus::ok();
  }

  ScopedAStatus readEnergyMeter(
      const vector<int32_t>& in_channelIds,
      vector<EnergyMeasurement>* _aidl_return) override {
    _aidl_return->clear();
    return ScopedAStatus::ok();
  }

 private:
  vector<PowerEntity> mPowerEntities;
};

/******************* Global variables *********************************/
std::shared_ptr<NfcPowerStats> gPowerStatsService = nullptr;

/*******************************************************************************
**
** Function         phNxpNciHal_registerToPowerStats()
**
** Description      Function to hook with android powerstats HAL.
**                  This abstracts power stats HAL implementation with power
**                  tracker feature.
** Parameters       None
** Returns          NFCSTATUS_FAILED or NFCSTATUS_SUCCESS
********************************************************************************/
NFCSTATUS phNxpNciHal_registerToPowerStats() {
  if (gPowerStatsService == nullptr) {
    gPowerStatsService = ndk::SharedRefBase::make<NfcPowerStats>();
    binder_status_t status = AServiceManager_addService(
        gPowerStatsService->asBinder().get(), kPowerStatsInstanceName.c_str());
    if (status != STATUS_OK) {
      NXPLOG_NCIHAL_E("%s: Failed to register IPowerStats service, status: %d",
                      __func__, status);
      gPowerStatsService = nullptr;
      return NFCSTATUS_FAILED;
    }
    NXPLOG_NCIHAL_I("%s: Registered IPowerStats service", __func__);
  }
  return NFCSTATUS_SUCCESS;
}

/*******************************************************************************
**
** Function         phNxpNciHal_unregisterPowerStats()
**
** Description      Function to unhook from android powerstats HAL.
**                  This abstracts power stats HAL implementation with power
**                  tracker feature.
** Parameters       None
** Returns          NFCSTATUS_FAILED or NFCSTATUS_SUCCESS
********************************************************************************/
NFCSTATUS phNxpNciHal_unregisterPowerStats() {
  // Service cannot be unregistered dynamically in AIDL.
  // We just keep it registered.
  return NFCSTATUS_SUCCESS;
}
