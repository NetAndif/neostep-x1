#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "TransportIcons.h"
#include "UiCursorHelper.h"
#include "../PluginProcessor.h"

class TransportOverlay : public juce::Component
{
public:
    TransportOverlay (NeostepX1AudioProcessor& proc,
                      const NeostepLayout& layoutRef,
                      const NeostepLookAndFeel& lookAndFeelRef)
        : audioProcessor (proc), layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, true);
    }

    ~TransportOverlay() override
    {
        closeBpmEditor (false);
    }

    void setBlinkOn (bool shouldBeOn)
    {
        if (blinkOn != shouldBeOn)
        {
            blinkOn = shouldBeOn;
            repaint();
        }
    }

    void refreshFromProcessor()
    {
        const auto state   = audioProcessor.getTransportState();
        const bool loop    = audioProcessor.isLoopEnabled();
        const bool arm     = audioProcessor.isRecArmed();
        const bool rec     = audioProcessor.isRecording();
        const bool host    = audioProcessor.isHostSyncEnabled();
        const double bpm   = audioProcessor.getDisplayBpm();
        const auto recMode = audioProcessor.getRecordMode();

        if (state != lastState
            || loop != lastLoop
            || arm != lastArm
            || rec != lastRec
            || host != lastHost
            || std::abs (bpm - lastBpm) >= 0.05
            || recMode != lastRecMode)
        {
            lastState   = state;
            lastLoop    = loop;
            lastArm     = arm;
            lastRec     = rec;
            lastHost    = host;
            lastBpm     = bpm;
            lastRecMode = recMode;
            repaint();
        }
        if (clrFlashTicks > 0) { --clrFlashTicks; repaint(); }
    }

    void resized() override
    {
        if (bpmEditor != nullptr)
        {
            const auto rect = layout.scaleRect (layout.bpmBox, getWidth(), getHeight()).toNearestInt();
            bpmEditor->setBounds (rect);
        }
    }

    bool hitTest (int x, int y) override
    {
        if (bpmEditor != nullptr && bpmEditor->isVisible())
            return true;

        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return false;

        const juce::Point<float> pt (static_cast<float> (x), static_cast<float> (y));

        return layout.scaleRect (layout.playButton,    w, h).contains (pt)
            || layout.scaleRect (layout.stopButton,    w, h).contains (pt)
            || layout.scaleRect (layout.pausButton,    w, h).contains (pt)
            || layout.scaleRect (layout.recButton,     w, h).contains (pt)
            || layout.scaleRect (layout.recStepButton, w, h).contains (pt)
            || layout.scaleRect (layout.recLiveButton, w, h).contains (pt)
            || layout.scaleRect (layout.recDubButton,  w, h).contains (pt)
            || layout.scaleRect (layout.recOvwrButton, w, h).contains (pt)
            || layout.scaleRect (layout.bpmBox,        w, h).contains (pt)
            || layout.scaleRect (layout.tapButton,     w, h).contains (pt)
            || layout.scaleRect (layout.syncButton,    w, h).contains (pt);
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        const float sx = static_cast<float> (w) / NeostepLayout::baseWidth;
        const float sy = static_cast<float> (h) / NeostepLayout::baseHeight;

        const auto playRect = layout.scaleRect (layout.playButton, w, h);
        const auto stopRect = layout.scaleRect (layout.stopButton, w, h);
        const auto loopRect = layout.scaleRect (layout.pausButton, w, h);
        const auto recRect  = layout.scaleRect (layout.recButton,  w, h);
        const auto bpmRect  = layout.scaleRect (layout.bpmBox,     w, h);
        const auto tapRect  = layout.scaleRect (layout.tapButton,  w, h);
        auto       syncRect = layout.scaleRect (layout.syncButton, w, h);

        const auto state   = audioProcessor.getTransportState();
        const bool playing = (state == NeostepX1AudioProcessor::TransportState::Playing);
        const bool paused  = (state == NeostepX1AudioProcessor::TransportState::Paused);
        const bool looping = audioProcessor.isLoopEnabled();
        const bool recArm  = audioProcessor.isRecArmed();
        const bool recAct  = audioProcessor.isRecording();
        const bool isHost  = audioProcessor.isHostSyncEnabled();

        const juce::Colour cyanCol  (0xff00d4ff);
        const juce::Colour amberCol (0xffff9f0a);
        const juce::Colour redCol   (0xffff3b30);
        const juce::Colour idleCol  (0xffaeb8c4);
        const juce::Colour whiteCol (0xffffffff);

        const juce::Colour playCol = playing ? cyanCol
                                             : (paused ? (blinkOn ? amberCol : amberCol.withAlpha (0.28f))
                                                       : idleCol);
        const juce::Colour stopCol = paused  ? amberCol : idleCol;
        const juce::Colour loopCol = looping ? cyanCol  : idleCol;
        const juce::Colour recCol  = recAct  ? redCol
                                             : (recArm ? (blinkOn ? redCol : redCol.withAlpha (0.35f))
                                                       : idleCol);

        TransportIcons::drawPlay   (g, playRect, playCol);
        TransportIcons::drawStop   (g, stopRect, stopCol);
        TransportIcons::drawLoop   (g, loopRect, loopCol);
        TransportIcons::drawRecord (g, recRect,  recCol);

        if (recAct || recArm)
        {
            g.setColour (recAct ? redCol : (blinkOn ? redCol.withAlpha (0.75f) : redCol.withAlpha (0.25f)));
            g.drawRoundedRectangle (recRect.reduced (2.0f * sx), 6.0f * sx, 1.5f * sx);
        }

        const auto activeRecMode = audioProcessor.getRecordMode();
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 24.0f * sy)));

        auto drawRecModeText = [&] (juce::Rectangle<float> baseRect,
                                    const juce::String& text,
                                    NeostepX1AudioProcessor::RecordMode mode)
        {
            const auto r = layout.scaleRect (baseRect, w, h);
            g.setColour (activeRecMode == mode ? redCol : idleCol);
            g.drawText (text, r, juce::Justification::centred, false);
        };

        drawRecModeText (layout.recStepButton, "STEP", NeostepX1AudioProcessor::RecordMode::Step);
        drawRecModeText (layout.recLiveButton, "LIVE", NeostepX1AudioProcessor::RecordMode::Live);
        drawRecModeText (layout.recDubButton,  "DUB",  NeostepX1AudioProcessor::RecordMode::Dub);

        const auto clrRect = layout.scaleRect (layout.recOvwrButton, w, h);
        g.setColour (clrFlashTicks > 0 ? amberCol : idleCol);
        g.drawText ("CLR", clrRect, juce::Justification::centred, false);

        if (bpmEditor == nullptr)
        {
            g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (11.0f, 32.0f * sy)));
            g.setColour (isHost ? cyanCol : whiteCol);
            g.drawText (juce::String (audioProcessor.getDisplayBpm(), 1), bpmRect, juce::Justification::centred, false);

            if (isDraggingBpm)
            {
                g.setColour (cyanCol.withAlpha (0.65f));
                g.drawRoundedRectangle (bpmRect.reduced (1.5f * sx), 4.0f * sx, 1.5f * sx);
            }
        }

        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 24.0f * sy)));
        g.setColour (whiteCol);
        g.drawText ("TAP", tapRect, juce::Justification::centred, false);

        const auto leftHalf  = syncRect.removeFromLeft (syncRect.getWidth() * 0.5f);
        const auto rightHalf = syncRect;

        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 24.0f * sy)));
        g.setColour (isHost ? cyanCol : whiteCol);
        g.drawText ("HOST", leftHalf, juce::Justification::centred, false);

        g.setColour (! isHost ? cyanCol : whiteCol);
        g.drawText ("INT", rightHalf, juce::Justification::centred, false);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (bpmEditor != nullptr)
            closeBpmEditor (true);

        const int w = getWidth();
        const int h = getHeight();
        const auto pos = event.position;

        if (layout.scaleRect (layout.playButton, w, h).contains (pos))
        {
            audioProcessor.pressPlay();
            repaint();
        }
        else if (layout.scaleRect (layout.stopButton, w, h).contains (pos))
        {
            audioProcessor.pressStop();
            repaint();
        }
        else if (layout.scaleRect (layout.pausButton, w, h).contains (pos))
        {
            audioProcessor.toggleLoop();
            repaint();
        }
        else if (layout.scaleRect (layout.recButton, w, h).contains (pos))
        {
            audioProcessor.pressRec();
            repaint();
        }
        else if (layout.scaleRect (layout.recStepButton, w, h).contains (pos))
        {
            audioProcessor.setRecordMode (NeostepX1AudioProcessor::RecordMode::Step);
            repaint();
        }
        else if (layout.scaleRect (layout.recLiveButton, w, h).contains (pos))
        {
            audioProcessor.setRecordMode (NeostepX1AudioProcessor::RecordMode::Live);
            repaint();
        }
        else if (layout.scaleRect (layout.recDubButton, w, h).contains (pos))
        {
            audioProcessor.setRecordMode (NeostepX1AudioProcessor::RecordMode::Dub);
            repaint();
        }
        else if (layout.scaleRect (layout.recOvwrButton, w, h).contains (pos))
        {
            audioProcessor.clearSelectedTrack (event.mods.isShiftDown());
            clrFlashTicks = 6;
            repaint();
        }
        else if (layout.scaleRect (layout.bpmBox, w, h).contains (pos))
        {
            bpmDragStartY   = pos.y;
            bpmDragLastY    = pos.y;
            bpmDragStartVal = audioProcessor.isHostSyncEnabled()
                                ? audioProcessor.getDisplayBpm()
                                : audioProcessor.getInternalBpm();
            bpmDragAccumDelta = 0.0;
            isDraggingBpm     = false;
            repaint();
        }
        else if (layout.scaleRect (layout.tapButton, w, h).contains (pos))
        {
            audioProcessor.tapTempo();
            repaint();
        }
        else if (layout.scaleRect (layout.syncButton, w, h).contains (pos))
        {
            audioProcessor.toggleHostSync();
            repaint();
        }
    }

    juce::MouseCursor getCursorForPosition (const juce::Point<float>& pos) const
    {
        if (bpmEditor != nullptr && bpmEditor->isVisible())
            return juce::MouseCursor::NormalCursor;

        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return juce::MouseCursor::NormalCursor;

        return UiCursorHelper::resolveCursor (
            pos,
            {
                layout.scaleRect (layout.playButton,    w, h),
                layout.scaleRect (layout.stopButton,    w, h),
                layout.scaleRect (layout.pausButton,    w, h),
                layout.scaleRect (layout.recButton,     w, h),
                layout.scaleRect (layout.recStepButton, w, h),
                layout.scaleRect (layout.recLiveButton, w, h),
                layout.scaleRect (layout.recDubButton,  w, h),
                layout.scaleRect (layout.recOvwrButton, w, h),
                layout.scaleRect (layout.tapButton,     w, h),
                layout.scaleRect (layout.syncButton,    w, h)
            },
            {
                layout.scaleRect (layout.bpmBox,        w, h)
            });
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (getCursorForPosition (e.position));
    }

    juce::MouseCursor getMouseCursor() override
    {
        return getCursorForPosition (getMouseXYRelative().toFloat());
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (bpmDragStartY < 0.0f)
            return;

        const float dy = event.position.y - bpmDragStartY;
        if (! isDraggingBpm && std::abs (dy) >= 3.0f)
            isDraggingBpm = true;

        if (isDraggingBpm)
        {
            const float stepDeltaY = bpmDragLastY - event.position.y;
            bpmDragLastY = event.position.y;

            const double pxPerStep = 6.0;
            const double bpmPerStep = event.mods.isShiftDown() ? 0.1 : 0.5;

            bpmDragAccumDelta += (static_cast<double> (stepDeltaY) / pxPerStep) * bpmPerStep;
            const double quantized = std::round (bpmDragAccumDelta / bpmPerStep) * bpmPerStep;

            if (std::abs (quantized) >= 0.05)
            {
                const double nextBpm = juce::jlimit (20.0, 300.0, bpmDragStartVal + quantized);
                audioProcessor.setInternalBpm (nextBpm);
                repaint();
            }
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        bpmDragStartY     = -1.0f;
        bpmDragLastY      = -1.0f;
        bpmDragAccumDelta = 0.0;
        if (isDraggingBpm)
        {
            isDraggingBpm = false;
            repaint();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& event) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (layout.scaleRect (layout.bpmBox, w, h).contains (event.position))
        {
            bpmDragStartY = -1.0f;
            isDraggingBpm = false;
            openBpmEditor();
        }
    }

private:
    void openBpmEditor()
    {
        closeBpmEditor (false);

        const int w = getWidth();
        const int h = getHeight();
        const float sy = static_cast<float> (h) / NeostepLayout::baseHeight;
        const auto rect = layout.scaleRect (layout.bpmBox, w, h).toNearestInt();

        auto editor = std::make_unique<juce::TextEditor>();
        editor->setBounds (rect);
        editor->setJustification (juce::Justification::centred);
        editor->setInputRestrictions (7, "0123456789.");
        editor->setFont (lookAndFeel.getRajdhaniFont (juce::jmax (11.0f, 28.0f * sy)));
        editor->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff121824));
        editor->setColour (juce::TextEditor::textColourId, juce::Colour (0xffffffff));
        editor->setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff00d4ff));
        editor->setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xff00d4ff));
        editor->setText (juce::String (audioProcessor.getDisplayBpm(), 1), false);
        editor->selectAll();

        editor->onReturnKey = [this]
        {
            closeBpmEditor (true);
        };

        editor->onEscapeKey = [this]
        {
            closeBpmEditor (false);
        };

        editor->onFocusLost = [this]
        {
            closeBpmEditor (true);
        };

        addAndMakeVisible (*editor);
        editor->grabKeyboardFocus();
        bpmEditor = std::move (editor);
        repaint();
    }

    void closeBpmEditor (bool commitValue)
    {
        if (bpmEditor == nullptr)
            return;

        auto editor = std::move (bpmEditor);
        editor->onReturnKey = nullptr;
        editor->onEscapeKey = nullptr;
        editor->onFocusLost = nullptr;

        if (commitValue)
        {
            const juce::String raw = editor->getText().trim();
            if (raw.isNotEmpty())
            {
                const double parsed = raw.getDoubleValue();
                if (parsed >= 20.0 && parsed <= 300.0)
                    audioProcessor.setInternalBpm (parsed);
            }
        }

        removeChildComponent (editor.get());
        repaint();
    }

    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    std::unique_ptr<juce::TextEditor> bpmEditor;

    bool blinkOn = true;
    int clrFlashTicks = 0;
    bool isDraggingBpm = false;
    float bpmDragStartY = -1.0f;
    float bpmDragLastY  = -1.0f;
    double bpmDragStartVal = 120.0;
    double bpmDragAccumDelta = 0.0;

    NeostepX1AudioProcessor::TransportState lastState = NeostepX1AudioProcessor::TransportState::Stopped;
    NeostepX1AudioProcessor::RecordMode lastRecMode = NeostepX1AudioProcessor::RecordMode::Live;
    bool lastLoop = true;
    bool lastArm  = false;
    bool lastRec  = false;
    bool lastHost = true;
    double lastBpm = 120.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportOverlay)
};
