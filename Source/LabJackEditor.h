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

#ifndef __LABJACKEDITOR_H__
#define __LABJACKEDITOR_H__

#include "LabJackThread.h"
#include <EditorHeaders.h>
#include <ProcessorHeaders.h>

class UtilityButton;
/**

User interface for LabJack devices.

@see SourceNode

*/
class SourceNode;

class LabJackEditor;
class LabJackCanvas;
class LabJackInterface;
class Annotation;
class ColorSelector;

class EditorBackground : public Component
{
public:
    EditorBackground (int nAI, int nDI);

private:
    void paint (Graphics& g);
    int nAI;
    int nDI;
};

class AIButton : public ToggleButton, public Timer
{
public:
    AIButton (int id, LabJackThread* thread);

    void setId (int id);
    int getId();
    void setEnabled (bool);
    void timerCallback();

    LabJackThread* thread;

    friend class LabJackEditor;

private:
    void paintButton (Graphics& g, bool isMouseOver, bool isButtonDown);

    int id;
    bool enabled;
};

class DIButton : public ToggleButton, public Timer
{
public:
    DIButton (int id, LabJackThread* thread);

    void setId (int id);
    int getId();
    void setEnabled (bool);
    void timerCallback();

    LabJackThread* thread;

    friend class LabJackEditor;

private:
    void paintButton (Graphics& g, bool isMouseOver, bool isButtonDown);

    int id;
    bool enabled;
};

class SourceTypeButton : public TextButton, public Timer
{
public:
    SourceTypeButton (int id, LabJackThread* thread, SOURCE_TYPE source);

    void setId (int id);
    int getId();
    void toggleSourceType();
    void timerCallback();

    void update (SOURCE_TYPE sourceType);

    LabJackThread* thread;

    friend class LabJackEditor;

private:
    int id;
    bool enabled;
};

class FifoMonitor : public Component, public Timer
{
public:
    FifoMonitor (LabJackThread* thread);

    void setFillPercentage (float percentage);

    void timerCallback();

private:
    void paint (Graphics& g);

    float fillPercentage;
    LabJackThread* thread;
    int id;
};

class BackgroundLoader : public Thread
{
public:
    BackgroundLoader (LabJackThread* t, LabJackEditor* e);
    ~BackgroundLoader();
    void run();

private:
    LabJackThread* t;
    LabJackEditor* e;
};

class PopupConfigurationWindow : public Component, public ComboBox::Listener, public Button::Listener
{
public:
    /** Constructor */
    PopupConfigurationWindow (LabJackEditor* editor);

    /** Destructor */
    ~PopupConfigurationWindow() {}

    void comboBoxChanged (ComboBox*);
    void buttonClicked (Button* button) override;

    void paint (Graphics& g) override;

private:
    LabJackEditor* editor;

    ScopedPointer<Label> analogLabel;
    ScopedPointer<ComboBox> analogChannelCountSelect;

    ScopedPointer<Label> digitalLabel;
    ScopedPointer<ComboBox> digitalChannelCountSelect;

    ScopedPointer<Label> digitalReadLabel;
    ScopedPointer<ComboBox> digitalReadSelect;

    OwnedArray<ToggleButton> digitalPortButtons;
};

class LabJackEditor : public GenericEditor, public ComboBox::Listener, public Button::Listener
{
public:
    /** Constructor */
    LabJackEditor (GenericProcessor* parentNode, LabJackThread* thread);

    /** Destructor */
    virtual ~LabJackEditor();

    void draw();

    void update (int analogCount, int digitalCount, int digitalRead);

    void buttonEvent (Button* button);
    void comboBoxChanged (ComboBox*);

    /** Respond to button presses */
    void buttonClicked (Button* button) override;

    void startAcquisition() override;
    void stopAcquisition() override;

    void saveCustomParametersToXml (XmlElement*) override;
    void loadCustomParametersFromXml (XmlElement*) override;

    int getTotalAvailableAnalogInputs() { return thread->getTotalAvailableAnalogInputs(); };
    int getTotalAvailableDigitalInputs() { return thread->getTotalAvailableDigitalInputs(); };

    int getNumActiveAnalogInputs() { return thread->getNumActiveAnalogInputs(); };
    int getNumActiveDigitalInputs() { return thread->getNumActiveDigitalInputs(); };

    int getDigitalReadSize() { return thread->getDigitalReadSize(); };

    int getNumPorts() { return thread->getNumPorts(); };
    bool getPortState (int idx) { return thread->getPortState (idx); };
    void setPortState (int idx, bool state) { thread->setPortState (idx, state); };

private:
    OwnedArray<AIButton> aiButtons;
    OwnedArray<TextButton> sourceTypeButtons;
    OwnedArray<DIButton> diButtons;

    ScopedPointer<ComboBox> deviceSelectBox;
    ScopedPointer<ComboBox> sampleRateSelectBox;
    ScopedPointer<ComboBox> voltageRangeSelectBox;
    ScopedPointer<FifoMonitor> fifoMonitor;

    ScopedPointer<UtilityButton> configureDeviceButton;

    Array<File> savingDirectories;

    ScopedPointer<BackgroundLoader> uiLoader;
    ScopedPointer<EditorBackground> background;

    PopupConfigurationWindow* currentConfigWindow;

    LabJackThread* thread;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabJackEditor);
};

#endif // __LABJACKEDITOR_H__