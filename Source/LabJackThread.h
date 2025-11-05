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

#ifndef __LABJACKTHREAD_H__
#define __LABJACKTHREAD_H__

#include <DataThreadHeaders.h>
#include <cmath>
#include <stdio.h>
#include <string.h>

#include "LabJackComponents.h"

class SourceNode;
class LabJackThread;
class LabJackEditor;

/**

	Communicates with LabJack devices.

	@see DataThread, SourceNode

*/

class LabJackThread : public DataThread
{
public:
    /** Constructor */
    LabJackThread (SourceNode* sn);

    /** Destructor */
    ~LabJackThread();

    /** Create the DataThread */
    static DataThread* createDataThread (SourceNode* sn);

    /** Create the custom editor */
    std::unique_ptr<GenericEditor> createEditor (SourceNode* sn);

    /** Not used -- buffer is updated by LabJackComponents class */
    bool updateBuffer();

    /** Returns true if the data source is connected, false otherwise.*/
    bool foundInputSource();

    /** Returns version and serial number info for hardware and API as XML.*/
    XmlElement getInfoXml();

    /** Called by ProcessorGraph to inform the thread whether the signal chain is loading */
    void initialize (bool signalChainIsLoading) override;

    // Connect to first available device
    int openConnection();

    // Helper method for loading...
    int swapConnection (String productName);

    /** Initializes data transfer.*/
    bool startAcquisition() override;

    /** Stops data transfer.*/
    bool stopAcquisition() override;

    /** Update settings */
    void updateSettings (OwnedArray<ContinuousChannel>* continuousChannels,
                         OwnedArray<EventChannel>* eventChannels,
                         OwnedArray<SpikeChannel>* spikeChannels,
                         OwnedArray<DataStream>* dataStreams,
                         OwnedArray<DeviceInfo>* devices,
                         OwnedArray<ConfigurationObject>* configurationObjects) override;

    String getDeviceName() const { return mLabJack->device->getName(); };
    String getProductName() const { return mLabJack->device->productName; };

    void updateAnalogChannels();
    void updateDigitalChannels();

    // Returns total number of available analog inputs on device
    int getTotalAvailableAnalogInputs() { return mLabJack->device->numAIChannels; };

    // Returns total number of available digital inputs on device
    int getTotalAvailableDigitalInputs() { return mLabJack->device->numDIChannels; };

    // Returns number of currently active analog inputs
    int getNumActiveAnalogInputs() { return mLabJack->getNumActiveAnalogInputs(); };
    void setNumActiveAnalogChannels (int numChannels) { mLabJack->setNumActiveAnalogInputs (numChannels); };

    // Returns number of currently active digital inputs
    int getNumActiveDigitalInputs() { return mLabJack->getNumActiveDigitalInputs(); };
    void setNumActiveDigitalChannels (int numChannels) { mLabJack->setNumActiveDigitalInputs (numChannels); };

    // Returns size of current digital read setting
    int getDigitalReadSize() { return mLabJack->getDigitalReadSize(); };
    void setDigitalReadSize (int size) { mLabJack->setDigitalReadSize (size); };

    // Returns the state of the digital ports to be used as input
    int getNumPorts() { return mLabJack->getNumPorts(); };
    bool getPortState (int portIdx) { return mLabJack->getPortState (portIdx); };
    void setPortState (int portIdx, bool state) { mLabJack->setPortState (portIdx, state); };

    // Get a list of available devices
    Array<LabJackDevice*> getDevices();
    int getDeviceIndex() { return deviceIndex; };

    Array<SettingsRange> getVoltageRanges();
    int getVoltageRangeIndex() { return voltageRangeIndex; };

    Array<double> getSampleRates();
    int getSampleRateIndex() { return sampleRateIndex; };

    bool toggleAIChannel (int channelIndex);
    bool toggleDIChannel (int channelIndex);

    SOURCE_TYPE getSourceTypeForInput (int index);
    void toggleSourceType (int id);

    int getNumAvailableDevices() { return dm->getNumAvailableDevices(); };
    void selectFromAvailableDevices();

    void setDeviceIndex (int deviceIndex);

    /** Sets the voltage range of the data source. */
    void setVoltageRange (int rangeIndex);

    /** Sets the sample rate of the data source. */
    void setSampleRate (int rateIndex);

    /** Returns the sample rate of the data source.*/
    float getSampleRate();

    /** Responds to broadcast messages sent during acquisition */
    void handleBroadcastMessage (const String& msg, const int64 systemTimeMillis) override;

    /** Responds to config messages sent while acquisition is stopped */
    String handleConfigMessage (const String& msg) override;

    CriticalSection* getMutex()
    {
        return &displayMutex;
    }

    friend class AIButton;
    friend class DIButton;
    friend class SourceTypeButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabJackThread);

private:
    LabJackEditor* editor;

    /* Manages connected LabJack devices */
    ScopedPointer<LabJackDeviceManager> dm;

    /* Flag any available devices */
    bool inputAvailable;

    /* Handle to current LabJack device */
    ScopedPointer<LabJack> mLabJack;

    /* Array of source streams -- one per connected LabJack device */
    OwnedArray<DataStream> sourceStreams;

    /* Selectable device properties */
    int deviceIndex = 0;
    int sampleRateIndex = -1;
    int voltageRangeIndex = 0;

    bool isRecording;

    CriticalSection displayMutex;

    void closeConnection();

    Array<float> fillPercentage;
};

#endif // __LABJACKTHREAD_H__