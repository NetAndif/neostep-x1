#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "PresetLcdDisplay.h"
#include "UiCursorHelper.h"
#include "../PluginProcessor.h"

class HeaderOverlay : public juce::Component
{
public:
    HeaderOverlay (NeostepX1AudioProcessor& proc,
                   const NeostepLayout& layoutRef,
                   const NeostepLookAndFeel& lookAndFeelRef)
        : audioProcessor (proc),
          layout (layoutRef),
          lookAndFeel (lookAndFeelRef),
          presetLcd (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, true);
        presetLcd.setMouseCursor (juce::MouseCursor::PointingHandCursor);

        addAndMakeVisible (presetLcd);

        auto& pm = audioProcessor.getPresetManager();
        presetLcd.setPresetInfo (pm.getCurrentPresetName(), pm.isCurrentPresetFactory());

        presetLcd.onPrevPreset = [this]
        {
            savedFlashTicks = 0;
            audioProcessor.getPresetManager().stepPreset (-1);
            syncPresetDisplay();
        };

        presetLcd.onNextPreset = [this]
        {
            savedFlashTicks = 0;
            audioProcessor.getPresetManager().stepPreset (1);
            syncPresetDisplay();
        };

        presetLcd.onContextMenu = [this]
        {
            showPresetContextMenu();
        };
    }

    std::function<void()> onAboutRequested;

    void refreshFromProcessor()
    {
        syncPresetDisplay();

        if (savedFlashTicks > 0)
        {
            --savedFlashTicks;
            repaint();
        }

        const auto rev = audioProcessor.getStateRevision();
        if (rev != lastRev)
        {
            lastRev = rev;
            repaint();
        }
    }

    void resized() override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        presetLcd.setBounds (layout.scaleRect (layout.presetBox, w, h).toNearestInt());
    }

    bool hitTest (int x, int y) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return false;

        const juce::Point<float> pt (static_cast<float> (x), static_cast<float> (y));
        return layout.scaleRect (layout.metroButton, w, h).contains (pt)
            || layout.scaleRect (layout.midiThruButton, w, h).contains (pt)
            || layout.scaleRect (layout.settingsButton, w, h).contains (pt)
            || layout.scaleRect (layout.titleBox, w, h).contains (pt)
            || layout.scaleRect (layout.presetButton, w, h).contains (pt)
            || presetLcd.getBounds().contains (x, y);
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        const float sy = static_cast<float> (h) / NeostepLayout::baseHeight;

        const juce::Colour cyanCol  (0xff00d4ff);
        const juce::Colour amberCol (0xffff9f0a);
        const juce::Colour greenCol (0xff4ade80);
        const juce::Colour idleCol  (0xffaeb8c4);

        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 24.0f * sy)));

        // METRO
        const bool metroFullOn  = audioProcessor.isMetronomeEnabled() && audioProcessor.isMetronomeMidiClick();
        const bool metroCountIn = (! audioProcessor.isMetronomeEnabled()) && audioProcessor.isMetronomeMidiClick();
        const auto metroRect    = layout.scaleRect (layout.metroButton, w, h);

        const char* metroText = metroFullOn ? "ON" : (metroCountIn ? "COUNT-IN" : "OFF");
        g.setColour (metroFullOn ? cyanCol : (metroCountIn ? amberCol : idleCol));
        g.drawText (metroText, metroRect, juce::Justification::centred, false);

        // MIDI THRU (OFF | REC | ON)
        const auto thru = audioProcessor.getMidiThruMode();
        const char* thruText = (thru == NeostepX1AudioProcessor::MidiThruMode::Off) ? "OFF"
                             : (thru == NeostepX1AudioProcessor::MidiThruMode::Rec) ? "REC" : "ON";
        const auto thruRect = layout.scaleRect (layout.midiThruButton, w, h);
        g.setColour (thru == NeostepX1AudioProcessor::MidiThruMode::Off ? idleCol
                     : (thru == NeostepX1AudioProcessor::MidiThruMode::Rec ? amberCol : cyanCol));
        g.drawText (thruText, thruRect, juce::Justification::centred, false);

        // SETTINGS
        const bool cfgOpen = audioProcessor.isSettingsOverlayOpen();
        const auto cfgRect = layout.scaleRect (layout.settingsButton, w, h);
        if (cfgOpen)
        {
            g.setColour (greenCol);
            g.drawText ("OPEN", cfgRect, juce::Justification::centred, false);
        }
        else
        {
            g.setColour (idleCol);
            g.drawText ("SETTINGS", cfgRect, juce::Justification::centred, false);
        }

        // SAVE-Button (auf dem Button-Feld rechts neben SETTINGS)
        const auto saveBtnRect = layout.scaleRect (layout.presetButton, w, h);
        const bool isFactory = audioProcessor.getPresetManager().isCurrentPresetFactory();
        const bool showingSaved = (savedFlashTicks > 0);
        g.setColour (showingSaved ? greenCol : (isFactory ? idleCol : amberCol));
        g.drawText (showingSaved ? "SAVED" : "SAVE", saveBtnRect, juce::Justification::centred, false);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();

        if (layout.scaleRect (layout.metroButton, w, h).contains (e.position))
        {
            const bool metroFullOn  = audioProcessor.isMetronomeEnabled() && audioProcessor.isMetronomeMidiClick();
            const bool metroCountIn = (! audioProcessor.isMetronomeEnabled()) && audioProcessor.isMetronomeMidiClick();

            if (! metroFullOn && ! metroCountIn)
            {
                const int bars = audioProcessor.getMetronomeCountInBars() > 0
                    ? audioProcessor.getMetronomeCountInBars()
                    : 1;
                audioProcessor.setMetronomeCountInBars (bars);
                audioProcessor.setMetronomeEnabled (false);
                audioProcessor.setMetronomeMidiClick (true);
            }
            else if (metroCountIn)
            {
                audioProcessor.setMetronomeCountInBars (0);
                audioProcessor.setMetronomeEnabled (true);
                audioProcessor.setMetronomeMidiClick (true);
            }
            else
            {
                audioProcessor.setMetronomeCountInBars (0);
                audioProcessor.setMetronomeEnabled (false);
                audioProcessor.setMetronomeMidiClick (false);
            }
            repaint();
        }
        else if (layout.scaleRect (layout.midiThruButton, w, h).contains (e.position))
        {
            audioProcessor.cycleMidiThruMode (e.mods.isPopupMenu() ? -1 : 1);
            repaint();
        }
        else if (layout.scaleRect (layout.settingsButton, w, h).contains (e.position))
        {
            audioProcessor.toggleSettingsOverlayOpen();
            repaint();
        }
        else if (layout.scaleRect (layout.titleBox, getWidth(), getHeight()).contains (e.position))
        {
            if (onAboutRequested)
                onAboutRequested();
            return;
        }
        else if (layout.scaleRect (layout.presetButton, w, h).contains (e.position))
        {
            if (e.mods.isPopupMenu())
            {
                showPresetContextMenu();
            }
            else
            {
                auto& pm = audioProcessor.getPresetManager();
                const bool isFactory = pm.isCurrentPresetFactory();
                if (pm.saveUserPreset (pm.getCurrentPresetName(), ! isFactory))
                {
                    savedFlashTicks = 36;
                    syncPresetDisplay();
                    repaint();
                }
            }
        }
    }

    juce::MouseCursor getMouseCursor() override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return juce::MouseCursor::NormalCursor;

        return UiCursorHelper::resolveCursor (
            getMouseXYRelative().toFloat(),
            {
                layout.scaleRect (layout.titleBox,       w, h),
                layout.scaleRect (layout.metroButton,    w, h),
                layout.scaleRect (layout.midiThruButton, w, h),
                layout.scaleRect (layout.settingsButton, w, h),
                layout.scaleRect (layout.presetButton,   w, h),
                presetLcd.getBounds().toFloat()
            });
    }

    void mouseMove (const juce::MouseEvent&) override
    {
        setMouseCursor (getMouseCursor());
    }

private:
    void syncPresetDisplay()
    {
        auto& pm = audioProcessor.getPresetManager();
        if (savedFlashTicks > 0)
            presetLcd.setPresetInfo ("SAVED", false);
        else
            presetLcd.setPresetInfo (pm.getCurrentPresetName(), pm.isCurrentPresetFactory());
    }

    void openNameDialog (const juce::String& title,
                         const juce::String& initialText,
                         const juce::String& okButtonText,
                         std::function<void (const juce::String&)> onConfirm)
    {
        auto* dialog = new juce::AlertWindow (title,
                                              "Enter a preset name:",
                                              juce::MessageBoxIconType::NoIcon);
        dialog->addTextEditor ("name", initialText, "Preset Name");
        dialog->addButton (okButtonText, 1, juce::KeyPress (juce::KeyPress::returnKey));
        dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        dialog->enterModalState (true,
            juce::ModalCallbackFunction::create (
                [this, dialog, onConfirm = std::move (onConfirm)] (int btn)
                {
                    if (btn == 1)
                    {
                        const auto entered = dialog->getTextEditorContents ("name").trim();
                        if (entered.isNotEmpty() && onConfirm)
                            onConfirm (entered);
                    }
                    delete dialog;
                }),
            true);
    }

    void showPresetContextMenu()
    {
        auto& pm = audioProcessor.getPresetManager();
        const bool isFactory = pm.isCurrentPresetFactory();
        const juce::String currentName = pm.getCurrentPresetName();

        juce::PopupMenu menu;
        menu.addItem (1, isFactory ? "Save as New User Preset" : "Save Preset");
        menu.addItem (2, "Save As...");
        menu.addItem (3, "Rename");
        menu.addItem (4, "Delete User Preset", ! isFactory, false);
        menu.addSeparator();
        menu.addItem (5, "Open Presets Folder");

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetLcd),
                            [this, isFactory, currentName] (int result)
                            {
                                auto& presetMgr = audioProcessor.getPresetManager();
                                switch (result)
                                {
                                    case 1:
                                        if (presetMgr.saveUserPreset (currentName, ! isFactory))
                                            savedFlashTicks = 36;
                                        syncPresetDisplay();
                                        repaint();
                                        break;

                                    case 2:
                                        openNameDialog ("Save Preset As",
                                                        currentName + " Copy",
                                                        "Save",
                                                        [this] (const juce::String& entered)
                                                        {
                                                            if (audioProcessor.getPresetManager().saveUserPreset (entered, false))
                                                                savedFlashTicks = 36;
                                                            syncPresetDisplay();
                                                            repaint();
                                                        });
                                        break;

                                    case 3:
                                        openNameDialog ("Rename Preset",
                                                        currentName,
                                                        "Rename",
                                                        [this] (const juce::String& entered)
                                                        {
                                                            audioProcessor.getPresetManager().renameCurrentPreset (entered);
                                                            savedFlashTicks = 0;
                                                            syncPresetDisplay();
                                                            repaint();
                                                        });
                                        break;

                                    case 4:
                                        audioProcessor.getPresetManager().deleteCurrentUserPreset();
                                        savedFlashTicks = 0;
                                        syncPresetDisplay();
                                        repaint();
                                        break;

                                    case 5:
                                        audioProcessor.getPresetManager().getUserFolder().getParentDirectory().startAsProcess();
                                        break;

                                    default:
                                        break;
                                }
                            });
    }

    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;
    PresetLcdDisplay presetLcd;
    uint64_t lastRev = 0;
    int savedFlashTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeaderOverlay)
};
