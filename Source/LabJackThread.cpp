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

#include "LabJackThread.h"
#include "LabJackEditor.h"
#include <stdexcept>

DataThread* LabJackThread::createDataThread (SourceNode* sn)
{
    return new LabJackThread (sn);
}

std::unique_ptr<GenericEditor> LabJackThread::createEditor (SourceNode* sn)
{
    std::unique_ptr<LabJackEditor> ed = std::make_unique<LabJackEditor> (sn, this);

    editor = ed.get();

    return ed;
}

LabJackThread::LabJackThread (SourceNode* sn) : DataThread (sn),
                                            inputAvailable (false)
{
    dm = new LabJackDeviceManager();

    dm->scanForDevices();

    if (dm->getNumAvailableDevices() > 0 && dm->getDeviceAtIndex (0)->getName() != "Simulated")
        inputAvailable = true;

    openConnection();
}

LabJackThread::~LabJackThread()
{
}

void LabJackThread::initialize (bool signalChainIsLoading)
{
    //Not needed for LabJack devices
}

String LabJackThread::handleConfigMessage (const String& msg)
{
    //TODO:
    return " ";
}

void LabJackThread::handleBroadcastMessage (const String& msg, const int64 systemTimeMillis)
{
    //TODO
}

void LabJackThread::updateSettings (OwnedArray<ContinuousChannel>* continuousChannels,
                                  OwnedArray<EventChannel>* eventChannels,
                                  OwnedArray<SpikeChannel>* spikeChannels,
                                  OwnedArray<DataStream>* dataStreams,
                                  OwnedArray<DeviceInfo>* devices,
                                  OwnedArray<ConfigurationObject>* configurationObjects)
{
    if (! foundInputSource())
        return;

    if (sourceStreams.size() == 0) // initialize data streams
    {
        DataStream::Settings settings {
            getProductName(),
            "Analog input channels from a LabJack device",
            "identifier",

            getSampleRate()

        };

        sourceStreams.add (new DataStream (settings));
    }
    else if (sourceStreams[0]->getSampleRate() != getSampleRate())
    {
        sourceStreams.clear();

        DataStream::Settings settings {
            getProductName(),
            "Analog input channels from a LabJack device",
            "identifier",

            getSampleRate()

        };

        sourceStreams.add (new DataStream (settings));
    }

    dataStreams->clear();
    eventChannels->clear();
    continuousChannels->clear();
    spikeChannels->clear();
    devices->clear();
    configurationObjects->clear();

    for (int i = 0; i < sourceStreams.size(); i++)
    {
        DataStream* currentStream = sourceStreams[i];

        currentStream->setName (getProductName());

        currentStream->clearChannels();

        for (int ch = 0; ch < getNumActiveAnalogInputs(); ch++)
        {
            if (mLabJack->ai[ch]->isEnabled())
            {
                float bitVolts = mLabJack->getVoltageRange().max / 32768.0;

                ContinuousChannel::Settings settings {
                    ContinuousChannel::Type::ADC,
                    mLabJack->ai[ch]->getName(),
                    "Analog Input channel from a LabJack device",
                    "identifier",

                    bitVolts,

                    currentStream
                };

                continuousChannels->add (new ContinuousChannel (settings));
            }
        }

        if (getNumActiveDigitalInputs() > 0) {
            EventChannel::Settings settings {
                EventChannel::Type::TTL,
                getProductName() + "Digital Input Line",
                "Digital Line from a LabJack device containing " + String (mLabJack->di.size()) + " inputs",
                "identifier",
                currentStream,
                mLabJack->di.size()
            };

            eventChannels->add (new EventChannel (settings));
        }


        dataStreams->add (new DataStream (*currentStream)); // copy existing stream
    }
}

Array<LabJackDevice*> LabJackThread::getDevices()
{
    Array<LabJackDevice*> deviceList;

    for (int i = 0; i < dm->getNumAvailableDevices(); i++)
        deviceList.add (dm->getDeviceAtIndex (i));

    return deviceList;
}

int LabJackThread::openConnection()
{
    mLabJack = new LabJack (dm->getDeviceAtIndex (0));

    sourceBuffers.add (new DataBuffer (getNumActiveAnalogInputs(), 10000));

    mLabJack->aiBuffer = sourceBuffers.getLast();

    sampleRateIndex = -1;

    for (int i = 0; i < mLabJack->sampleRates.size(); i++)
    {
        if (mLabJack->sampleRates[i] == 30000.0) // default to 30 kHz
        {
            sampleRateIndex = i;
            break;
        }
    }

    // otherwise set to highest possible rate
    if (sampleRateIndex == -1)
        sampleRateIndex = mLabJack->sampleRates.size() - 1;

    setSampleRate (sampleRateIndex);

    voltageRangeIndex = mLabJack->device->voltageRanges.size() - 1;
    setVoltageRange (voltageRangeIndex);

    return 0;
}

void LabJackThread::selectFromAvailableDevices()
{
    PopupMenu deviceSelect;
    StringArray productNames;

    for (int i = 0; i < getNumAvailableDevices(); i++)
    {
        String productName = dm->getDeviceAtIndex (i)->productName;
        if (! (productName == getProductName()))
        {
            productNames.add (productName);
            deviceSelect.addItem (productNames.size(), "Swap to " + productName);
        }
    }
    int selectedDeviceIndex = deviceSelect.show();

    if (selectedDeviceIndex == 0) //user clicked outside of popup window
        return;

    String selectedProduct = productNames[selectedDeviceIndex - 1];

    for (auto& dev : getDevices())
    {
        if (dev->productName == selectedProduct)
        {
            swapConnection (dev->getName());
            break;
        }
    }
}

void LabJackThread::updateAnalogChannels()
{
    sourceBuffers.removeLast();
    sourceBuffers.add (new DataBuffer (getNumActiveAnalogInputs(), 10000));
    mLabJack->aiBuffer = sourceBuffers.getLast();

    for (auto& channel : mLabJack->ai)
    {
        if (! channel->isEnabled())
            channel->setEnabled (true);
    }

    sourceStreams.clear();
}

void LabJackThread::updateDigitalChannels()
{
    for (auto& channel : mLabJack->di)
    {
        if (! channel->isEnabled())
            channel->setEnabled (true);
    }
}

int LabJackThread::swapConnection (String deviceName)
{
    int deviceIdx = -1;

    for (auto& dev : getDevices())
    {
        deviceIdx++;

        if (dev->getName() == deviceName)
        {
            mLabJack = new LabJack (dev);

            sourceBuffers.removeLast();
            sourceBuffers.add (new DataBuffer (getNumActiveAnalogInputs(), 10000));
            mLabJack->aiBuffer = sourceBuffers.getLast();

            deviceIndex = deviceIdx;
            setDeviceIndex (deviceIndex);

            sampleRateIndex = mLabJack->sampleRates.size() - 1;
            setSampleRate (sampleRateIndex);

            voltageRangeIndex = mLabJack->device->voltageRanges.size() - 1;
            setVoltageRange (voltageRangeIndex);

            sourceStreams.clear();

            break;
        }
    }

    setDeviceIndex (deviceIdx);

    return deviceIdx;
}

void LabJackThread::toggleSourceType (int id)
{
    mLabJack->toggleSourceType (id);
}

SOURCE_TYPE LabJackThread::getSourceTypeForInput (int index)
{
    return mLabJack->ai[index]->getSourceType();
}

void LabJackThread::closeConnection()
{
}

bool LabJackThread::toggleAIChannel (int index)
{
    mLabJack->ai[index]->setEnabled (! mLabJack->ai[index]->isEnabled());
    return mLabJack->ai[index]->isEnabled();
}

bool LabJackThread::toggleDIChannel (int index)
{
    mLabJack->di[index]->setEnabled (! mLabJack->di[index]->isEnabled());
    return mLabJack->di[index]->isEnabled();
}

void LabJackThread::setDeviceIndex (int index)
{
    deviceIndex = index;
}

void LabJackThread::setVoltageRange (int rangeIndex)
{
    voltageRangeIndex = rangeIndex;
    mLabJack->setVoltageRange (rangeIndex);
}

void LabJackThread::setSampleRate (int rateIndex)
{
    sampleRateIndex = rateIndex;
    mLabJack->setSampleRate (rateIndex);
}

float LabJackThread::getSampleRate()
{
    return mLabJack->getSampleRate();
}

Array<SettingsRange> LabJackThread::getVoltageRanges()
{
    return mLabJack->device->voltageRanges;
}

Array<double> LabJackThread::getSampleRates()
{
    return mLabJack->sampleRates;
}

bool LabJackThread::foundInputSource()
{
    return inputAvailable;
}

XmlElement LabJackThread::getInfoXml()
{
    //TODO:
    XmlElement labjack_info ("LabJack");
    XmlElement* api_info = new XmlElement ("API");
    //api_info->setAttribute("version", api.version);
    labjack_info.addChildElement (api_info);

    return labjack_info;
}

/** Initializes data transfer.*/
bool LabJackThread::startAcquisition()
{
    mLabJack->startThread();

    return true;
}

/** Stops data transfer.*/
bool LabJackThread::stopAcquisition()
{
    if (mLabJack->isThreadRunning())
    {
        mLabJack->signalThreadShouldExit();
    }
    return true;
}

bool LabJackThread::updateBuffer()
{
    return true;
}