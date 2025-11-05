/*
    ------------------------------------------------------------------

    This file is part of the Open Ephys GUI
    Copyright (C) 2024 Open Ephys

    ------------------------------------------------------------------

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.

*/

#include <chrono>
#include <math.h>

#include "LabJackComponents.h"
#include "LabJackM.h"

AnalogInput::AnalogInput (String name, int termCfgs) : InputChannel (name)
{
    sourceTypes.clear();
    // LabJack specific terminal configurations will be handled later
}

void LabJackDeviceManager::scanForDevices()
{
    devices.clear();

    int err;
    int deviceCount = 0;
    int aDeviceTypes[LJM_LIST_ALL_SIZE];
    int aConnectionTypes[LJM_LIST_ALL_SIZE];
    int aSerialNumbers[LJM_LIST_ALL_SIZE];
    int aIPAddresses[LJM_LIST_ALL_SIZE];

    err = LJM_ListAll(LJM_dtANY, LJM_ctANY, &deviceCount, aDeviceTypes, aConnectionTypes, aSerialNumbers, aIPAddresses);
    if (err != 0) {
        // Handle error
        devices.add (new LabJackDevice ("Simulated")); // Placeholder
        return;
    }

    for (int i = 0; i < deviceCount; i++) {
        char serialNumberStr[LJM_STRING_ALLOCATION_SIZE];
        sprintf(serialNumberStr, "%d", aSerialNumbers[i]);
        LabJackDevice* newDevice = new LabJackDevice(String(serialNumberStr));

        // Get device info
        int handle;
        err = LJM_OpenS("ANY", "ANY", serialNumberStr, &handle);
        if (err != 0) {
            delete newDevice;
            continue;
        }

        char productName[LJM_STRING_ALLOCATION_SIZE];
        LJM_eReadNameString(handle, "DEVICE_NAME_DEFAULT", productName);
        newDevice->productName = String(productName);

        double productNum;
        LJM_eReadName(handle, "PRODUCT_ID", &productNum);
        newDevice->productNum = (unsigned int)productNum;

        double serialNum;
        LJM_eReadName(handle, "SERIAL_NUMBER", &serialNum);
        newDevice->serialNum = (unsigned int)serialNum;

        // For now, let's assume T7
        newDevice->numAIChannels = 14;
        newDevice->numDIChannels = 23;


        LJM_Close(handle);

        devices.add(newDevice);
    }


    if (! devices.size())
        devices.add (new LabJackDevice ("Simulated")); // TODO: Make SimulatedClass derived from LabJackDevice
}

int LabJackDeviceManager::getDeviceIndexFromName (String name)
{
    for (int i = 0; i < devices.size(); i++)
        if (devices[i]->getName() == name)
            return i;

    return -1;
}

LabJack::LabJack (LabJackDevice* device_)
    : Thread ("LabJack-" + String (device_->getName())), device (device_)
{
    connect();

    digitalReadSize = device->digitalReadSize;

    // Pre-define reasonable sample rates
    float sample_rates[NUM_SAMPLE_RATES] = {
        1000.0f, 1250.0f, 1500.0f, 2000.0f, 2500.0f, 3000.0f, 3330.0f, 4000.0f, 5000.0f, 6250.0f, 8000.0f, 10000.0f, 12500.0f, 15000.0f, 20000.0f, 25000.0f, 30000.0f, 40000.0f
    };

    sampleRates.clear();

    int idx = 0;
    while (sample_rates[idx] <= device->sampleRateRange.max && idx < NUM_SAMPLE_RATES)
        sampleRates.add (sample_rates[idx++]);

    // Default to highest sample rate
    sampleRateIndex = sampleRates.size() - 1;

    // Default to largest voltage range
    voltageRangeIndex = device->voltageRanges.size() - 1;
}

void LabJack::connect()
{
    String deviceName = device->getName();

    if (deviceName == "Simulated")
    {
        device->isUSBDevice = false;
        device->sampleRateRange = SettingsRange (1000.0f, 30000.0f);
        device->voltageRanges.add (SettingsRange (-10.0f, 10.0f));
        device->productName = String ("No Device Detected");
    }
    else
    {
        int handle;
        int err = LJM_OpenS("ANY", "ANY", STR2CHR(deviceName), &handle);
        if (err != 0) {
            // Handle error
            return;
        }

        // For now, let's assume T7 and hardcode some values.
        // Later, we can query these from the device.
        device->isUSBDevice = true;
        device->sampleRateRange = SettingsRange(100, 100000);
        device->voltageRanges.add(SettingsRange(-10.0, 10.0));
        device->voltageRanges.add(SettingsRange(-1.0, 1.0));
        device->voltageRanges.add(SettingsRange(-0.1, 0.1));
        device->voltageRanges.add(SettingsRange(0.0, 10.0));
        device->voltageRanges.add(SettingsRange(0.0, 1.0));
        device->voltageRanges.add(SettingsRange(0.0, 0.1));

        ai.clear();
        for (int i = 0; i < device->numAIChannels; ++i) {
            ai.add(new AnalogInput("AIN" + String(i), 0));
        }

        di.clear();
        for (int i = 0; i < device->numDIChannels; ++i) {
            di.add(new InputChannel("FIO" + String(i)));
        }

        LJM_Close(handle);
    }
}

uint32 LabJack::getActiveDigitalLines()
{
    if (! getNumActiveDigitalInputs())
        return 0;

    uint32 linesEnabled = 0;
    for (int i = 0; i < di.size(); i++)
    {
        if (di[i]->isEnabled())
            linesEnabled += pow (2, i);
    }
    return linesEnabled;
}

void LabJack::run()
{
    if (device->getName() == "Simulated") {
        // Handle simulated data if necessary
        return;
    }

    int handle;
    int err;

    err = LJM_OpenS("ANY", "ANY", STR2CHR(device->getName()), &handle);
    if (err != 0) {
        LOGE("LJM_OpenS error: %d", err);
        return;
    }

    const int numChannels = getNumActiveAnalogInputs();
    if (numChannels == 0) {
        LJM_Close(handle);
        return;
    }

    int* aScanList = new int[numChannels];
    for(int i = 0; i < numChannels; i++) {
        err = LJM_NameToAddress(ai[i]->getName().toRawUTF8(), &aScanList[i], NULL);
        if (err != 0) {
             LOGE("LJM_NameToAddress error for %s: %d", ai[i]->getName().toRawUTF8(), err);
             delete[] aScanList;
             LJM_Close(handle);
             return;
        }
    }

    double scanRate = getSampleRate();
    int scansPerRead = scanRate / 2; // Read data twice per second

    SettingsRange vRange = getVoltageRange();
    LJM_eWriteName(handle, "AIN_ALL_RANGE", vRange.max);

    err = LJM_eStreamStart(handle, scansPerRead, numChannels, aScanList, &scanRate);
    if (err != 0) {
        LOGE("LJM_eStreamStart error: %d", err);
        delete[] aScanList;
        LJM_Close(handle);
        return;
    }

    ai_data.malloc(scansPerRead * numChannels);
    ai_timestamp = 0;

    while (!threadShouldExit()) {
        double deviceScanBacklog, ljmScanBacklog;
        err = LJM_eStreamRead(handle, ai_data, &deviceScanBacklog, &ljmScanBacklog);

        if (err != 0) {
            LOGE("LJM_eStreamRead error: %d", err);
            break;
        }

        float aiSamples[MAX_NUM_AI_CHANNELS];
        for (int i = 0; i < scansPerRead; i++) {
            for (int j = 0; j < numChannels; j++) {
                if (ai[j]->isEnabled()) {
                    aiSamples[j] = (float)ai_data[i * numChannels + j];
                } else {
                    aiSamples[j] = 0;
                }
            }

            ai_timestamp++;
            eventCode = 0;
            double ts;
            aiBuffer->addToBuffer(aiSamples, &ai_timestamp, &ts, &eventCode, 1);
        }
    }

    LJM_eStreamStop(handle);
    delete[] aScanList;
    LJM_Close(handle);
}