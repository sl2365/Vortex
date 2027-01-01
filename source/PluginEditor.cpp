#include "PluginEditor.h"
#include "ThemeBackdrop.h"
#include "SharedHeaderLayout.h"
#include "MidiLearnIcon.h"
#include <BinaryData.h>
#include <algorithm>
#include <cmath>
#if JUCE_WINDOWS
#include <windows.h>
#endif

namespace
{
const juce::Colour knobTrackColour(0xff343940);
const juce::Colour knobBodyColour(0xff2b3036);
const juce::Colour knobLabelColour(0xff8d949e);
const juce::Colour knobValueColour(knobLabelColour.brighter(0.18f));
const juce::Colour controlAccentColour(0xff79cba7);
const juce::Colour knobIndicatorColour(0xffd2b84f);
const std::array<juce::Colour, 4> effectHeaderColours {
    juce::Colour(0xff7bd0ce), // Chorus
    juce::Colour(0xffb698e3), // Phaser
    juce::Colour(0xffa0d39b), // Doubler
    juce::Colour(0xfff1ae72)  // Flanger
};
const juce::Colour bipolarLedColour(0xffd96b72);
const juce::Colour unipolarNegativeLedColour(0xff8f68cf);
const juce::Colour powerLedColour(0xff82d16a);
const juce::Colour presetAccentColour(0xff72b9a9);
// One disabled text shade for all sequencer captions and values, including
// JUCE's internal slider/combobox labels. Keep geometry opacity separate.
constexpr float sequencerDisabledOpacity = 0.48f;
bool sequencerDimmed(juce::Component& component)
{
    for (auto* current = &component; current != nullptr; current = current->getParentComponent())
        if (static_cast<bool>(current->getProperties().getWithDefault("sequencerDimmed", false)))
            return true;
    return false;
}
juce::Colour sequencerDisabledText(juce::Component& component)
{
    const auto& palette = templateTheme::getPalette(component.getLookAndFeel());
    return templateTheme::colour(palette, templateTheme::sequencerPanelBackground).interpolatedWith(
        templateTheme::colour(palette, templateTheme::text), sequencerDisabledOpacity);
}
struct ScopedSequencerGraphicsDim
{
    juce::Graphics& graphics;
    bool dim;
    ScopedSequencerGraphicsDim(juce::Graphics& g, juce::Component& component)
        : graphics(g), dim(sequencerDimmed(component))
    { if (dim) graphics.beginTransparencyLayer(sequencerDisabledOpacity); }
    ~ScopedSequencerGraphicsDim() { if (dim) graphics.endTransparencyLayer(); }
};
constexpr auto presetFileExtension = ".vortexpreset";
constexpr auto sequencerTargetDragPrefix = "vortex-sequencer-target:";

class CircularTextToggle final : public juce::ToggleButton
{
public:
    bool hitTest(int x, int y) override
    {
        if (!juce::ToggleButton::hitTest(x, y)) return false;
        const auto centre = getLocalBounds().toFloat().getCentre();
        const float dx = static_cast<float>(x) - centre.x;
        const float dy = static_cast<float>(y) - centre.y;
        const float radius = 0.5f * static_cast<float>(juce::jmin(getWidth(), getHeight()));
        return dx * dx + dy * dy <= radius * radius;
    }
};

// Horizontal chain ends, with a separate floating centre link.
void drawLinkGlyph(juce::Graphics& g, juce::Rectangle<float> bounds, bool linked)
{
    const auto c = bounds.getCentre();
    const float scale = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 18.0f;
    juce::Path sides;
    sides.startNewSubPath(c.x - 2.5f * scale, c.y - 3.8f * scale);
    sides.lineTo(c.x - 4.0f * scale, c.y - 3.8f * scale);
    sides.cubicTo(c.x - 8.5f * scale, c.y - 3.8f * scale,
                  c.x - 8.5f * scale, c.y + 3.8f * scale,
                  c.x - 4.0f * scale, c.y + 3.8f * scale);
    sides.lineTo(c.x - 2.5f * scale, c.y + 3.8f * scale);
    sides.startNewSubPath(c.x + 2.5f * scale, c.y - 3.8f * scale);
    sides.lineTo(c.x + 4.0f * scale, c.y - 3.8f * scale);
    sides.cubicTo(c.x + 8.5f * scale, c.y - 3.8f * scale,
                  c.x + 8.5f * scale, c.y + 3.8f * scale,
                  c.x + 4.0f * scale, c.y + 3.8f * scale);
    sides.lineTo(c.x + 2.5f * scale, c.y + 3.8f * scale);
    g.strokePath(sides, juce::PathStrokeType(1.6f * scale,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (linked)
    {
        juce::Path middle;
        middle.startNewSubPath(c.x - 2.0f * scale, c.y);
        middle.lineTo(c.x + 2.0f * scale, c.y);
        g.strokePath(middle, juce::PathStrokeType(1.6f * scale,
            juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

// Match Afterglow v1.98.6 circular Link artwork and themed button colours.
void paintCircularLinkButton(juce::Graphics& g, juce::ToggleButton& button,
                         bool active, bool enabled, bool highlighted, bool down)
{
    auto& lf = button.getLookAndFeel();
    const auto bounds = button.getLocalBounds().toFloat();
    const auto circle = bounds.reduced(0.5f);
    auto fill = templateTheme::ink(lf, active && enabled
        ? juce::Colour(0xff47432c) : juce::Colour(0xff242a30));
    if (highlighted && enabled) fill = fill.brighter(0.10f);
    if (down && enabled) fill = fill.darker(0.15f);
    g.setColour(fill);
    g.fillEllipse(circle);
    g.setColour(templateTheme::ink(lf, active && enabled
        ? knobIndicatorColour : (highlighted ? knobLabelColour : juce::Colour(0xff59616a))));
    g.drawEllipse(circle, 1.0f);
    g.setColour(templateTheme::ink(lf, enabled
        ? (active ? knobIndicatorColour : knobValueColour)
        : knobLabelColour).withAlpha(enabled ? 1.0f : 0.5f));
    drawLinkGlyph(g, bounds.reduced(2.5f), active);
}

juce::String parameterHelp(const juce::String& title,
                           const juce::String& description)
{
    // Use a single line where possible; let the existing two-line fitted
    // label handle longer descriptions. Normalize embedded line breaks.
    return title.toUpperCase() + " | "
        + description.replaceCharacters("\r\n", "  ").trim();
}

juce::Array<juce::File> presetFilesInFolder(const juce::File& folder)
{
    juce::Array<juce::File> files;
    if (! folder.isDirectory())
        return files;

    folder.findChildFiles(files, juce::File::findFiles, false);
    files.removeIf([](const juce::File& file)
    {
        return ! file.hasFileExtension(presetFileExtension);
    });
    std::sort(files.begin(), files.end(),
              [](const juce::File& first, const juce::File& second)
              {
                  return first.getFileNameWithoutExtension().compareNatural(
                             second.getFileNameWithoutExtension(), true) < 0;
              });
    return files;
}

juce::Path makeStarPath(juce::Rectangle<float> bounds)
{
    juce::Path path;
    const auto centre = bounds.getCentre();
    const float outerRadius = 0.5f * juce::jmin(bounds.getWidth(),
                                                bounds.getHeight());
    const float innerRadius = outerRadius * 0.43f;
    for (int point = 0; point < 10; ++point)
    {
        const float radius = (point % 2 == 0) ? outerRadius : innerRadius;
        const float angle = -juce::MathConstants<float>::halfPi
            + static_cast<float>(point)
                * juce::MathConstants<float>::pi / 5.0f;
        const juce::Point<float> position(
            centre.x + std::cos(angle) * radius,
            centre.y + std::sin(angle) * radius);
        if (point == 0)
            path.startNewSubPath(position);
        else
            path.lineTo(position);
    }
    path.closeSubPath();
    return path;
}

// THEME blends between the existing vortex image, neutral charcoal and
// the original solid aqua colour without changing the knob/control panels.
struct InterfaceSettings
{
    int scalePercent = 100;
    bool sequencerOpen = false;
    bool sequencerAnimate = false;
};

InterfaceSettings loadInterfaceSettings()
{
    InterfaceSettings settings;
    const auto file = VortexAudioProcessor::getSettingsDirectory()
        .getChildFile("Settings.ini");
    if (! file.existsAsFile())
        return settings;

    juce::StringArray lines;
    lines.addLines(file.loadFileAsString());
    bool inGuiSection = false;
    for (auto line : lines)
    {
        line = line.trim();
        if (line.startsWithChar('['))
        {
            inGuiSection = line.equalsIgnoreCase("[GUI]");
            continue;
        }
        if (! inGuiSection)
            continue;

        const int separator = line.indexOfChar('=');
        if (separator <= 0)
            continue;
        const auto key = line.substring(0, separator).trim();
        const auto value = line.substring(separator + 1).trim();
        if (key.equalsIgnoreCase("ScalePercent"))
            settings.scalePercent = juce::jlimit(75, 300, value.getIntValue());
        else if (key.equalsIgnoreCase("SequencerOpen"))
            settings.sequencerOpen = value.getIntValue() != 0;
        else if (key.equalsIgnoreCase("SequencerAnimate"))
            settings.sequencerAnimate = value.getIntValue() != 0;
    }
    return settings;
}

class PresetPopupList final : public juce::PopupMenu::CustomComponent,
                              private juce::ListBoxModel
{
public:
    PresetPopupList(juce::Array<juce::File> filesToUse,
                    const juce::File& currentFile,
                    const templateTheme::Palette& paletteToUse,
                    std::function<void(const juce::File&)> selectionCallback)
        : juce::PopupMenu::CustomComponent(false),
          files(std::move(filesToUse)),
          palette(paletteToUse),
          onSelected(std::move(selectionCallback)),
          list("Preset quick list", this)
    {
        list.setRowHeight(rowHeight);
        list.setColour(juce::ListBox::backgroundColourId,
                       templateTheme::colour(palette,templateTheme::menuBackground));
        list.setColour(juce::ListBox::outlineColourId,
                       juce::Colours::transparentBlack);
        list.setOutlineThickness(0);
        addAndMakeVisible(list);
        list.updateContent();

        const int currentRow = files.indexOf(currentFile);
        if (currentRow >= 0)
        {
            list.selectRow(currentRow, false, false);
            rowToReveal = currentRow;
        }
    }

    void getIdealSize(int& idealWidth, int& idealHeight) override
    {
        idealWidth = 224;
        idealHeight = juce::jmax(1, juce::jmin(maximumVisibleRows,
                                               files.size())) * rowHeight + 4;
    }

    void resized() override
    {
        // Leave the same two-pixel frame visible as the Mode and Type menus.
        list.setBounds(getLocalBounds().reduced(2));
        if (rowToReveal >= 0)
        {
            list.scrollToEnsureRowIsOnscreen(rowToReveal);
            rowToReveal = -1;
        }
    }

private:
    int getNumRows() override
    {
        return files.size();
    }

    void paintListBoxItem(int row, juce::Graphics& g, int width, int height,
                          bool rowIsSelected) override
    {
        if (! juce::isPositiveAndBelow(row, files.size()))
            return;

        if (rowIsSelected)
        {
            g.setColour(templateTheme::mapColour(palette, juce::Colour(0xff2a3037)));
            g.fillRoundedRectangle(3.0f, 1.0f,
                                   static_cast<float>(width - 6),
                                   static_cast<float>(height - 2), 2.0f);
        }

        g.setColour(rowIsSelected
            ? templateTheme::mapColour(palette, knobIndicatorColour).brighter(0.28f)
            : templateTheme::mapColour(palette, knobValueColour));
        g.setFont(getLookAndFeel().getPopupMenuFont());
        g.drawFittedText(files.getReference(row).getFileNameWithoutExtension(),
                         8, 0, juce::jmax(0, width - 16), height,
                         juce::Justification::centredLeft, 1, 0.75f);
    }

    void listBoxItemClicked(int row, const juce::MouseEvent&) override
    {
        chooseRow(row);
    }

    void returnKeyPressed(int row) override
    {
        chooseRow(row);
    }

    void chooseRow(int row)
    {
        if (! juce::isPositiveAndBelow(row, files.size()))
            return;

        if (onSelected)
            onSelected(files.getReference(row));
        triggerMenuItem();
    }

    static constexpr int rowHeight = 20;
    static constexpr int maximumVisibleRows = 20;
    juce::Array<juce::File> files;
    const templateTheme::Palette& palette;
    std::function<void(const juce::File&)> onSelected;
    juce::ListBox list;
    int rowToReveal = -1;
};
}

class VortexAudioProcessorEditor::FolderTreeItem final
    : public juce::TreeViewItem
{
public:
    FolderTreeItem(juce::File directoryToUse,
                   std::function<void(const juce::File&, bool)>
                       selectionCallback,
                   std::function<void(const juce::File&, bool,
                                      juce::Point<int>)> contextCallback,
                   bool favouriteItem = false,
                   int depth = 0)
        : directory(std::move(directoryToUse)),
          onSelected(std::move(selectionCallback)),
          onContext(std::move(contextCallback)),
          isFavouriteItem(favouriteItem)
    {
        if (isFavouriteItem || depth >= 32)
            return;

        if (depth == 0)
            addSubItem(new FolderTreeItem(
                directory, onSelected, onContext, true, depth + 1));

        juce::Array<juce::File> childDirectories;
        directory.findChildFiles(childDirectories, juce::File::findDirectories,
                                 false);
        std::sort(childDirectories.begin(), childDirectories.end(),
                  [](const juce::File& first, const juce::File& second)
                  {
                      return first.getFileName().compareNatural(
                                 second.getFileName(), true) < 0;
                  });
        for (const auto& child : childDirectories)
            if (! child.isSymbolicLink())
                addSubItem(new FolderTreeItem(
                    child, onSelected, onContext, false, depth + 1));
    }

    bool mightContainSubItems() override
    {
        return getNumSubItems() > 0;
    }

    juce::String getUniqueName() const override
    {
        return isFavouriteItem
            ? directory.getFullPathName() + "::Favourites"
            : directory.getFullPathName();
    }

    int getItemHeight() const override
    {
        return 22;
    }

    void paintItem(juce::Graphics& g, int width, int height) override
    {
        if (isSelected())
        {
            g.setColour(templateTheme::ink(*this, presetAccentColour).withAlpha(0.30f));
            g.fillRoundedRectangle(0.0f, 1.0f, static_cast<float>(width),
                                   static_cast<float>(height - 2), 3.0f);
        }

        if (isFavouriteItem)
        {
            g.setColour(isSelected() ? templateTheme::ink(*this, knobIndicatorColour)
                                     : templateTheme::ink(*this, knobLabelColour).brighter(0.12f));
            g.fillPath(makeStarPath({ 2.0f,
                static_cast<float>(height) * 0.5f - 6.0f,
                12.0f, 12.0f }));
        }
        else
        {
            const auto folderBounds = juce::Rectangle<float>(
                2.0f, static_cast<float>(height) * 0.5f - 5.0f,
                13.0f, 10.0f);
            g.setColour(isSelected() ? templateTheme::ink(*this, knobIndicatorColour)
                                     : templateTheme::ink(*this, knobLabelColour).brighter(0.12f));
            g.fillRoundedRectangle(folderBounds, 1.5f);
            g.fillRect(folderBounds.getX() + 1.5f,
                       folderBounds.getY() - 2.0f, 5.0f, 3.0f);
        }
        g.setColour(isSelected() ? juce::Colours::white
                                 : templateTheme::ink(*this, knobValueColour));
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawFittedText(isFavouriteItem ? "Favourites"
                                         : directory.getFileName(),
                         21, 0, juce::jmax(0, width - 24), height,
                         juce::Justification::centredLeft, 1);
    }

    void itemSelectionChanged(bool isNowSelected) override
    {
        if (isNowSelected && onSelected)
            onSelected(directory, isFavouriteItem);
        repaintItem();
    }

    void itemClicked(const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu() && onContext)
            onContext(directory, isFavouriteItem,
                      event.getScreenPosition());
    }

    FolderTreeItem* findItemForDirectory(const juce::File& target,
                                         bool findFavourites = false)
    {
        if (isFavouriteItem == findFavourites
            && (findFavourites || directory == target))
            return this;

        for (int index = 0; index < getNumSubItems(); ++index)
            if (auto* child = dynamic_cast<FolderTreeItem*>(getSubItem(index)))
                if (auto* match = child->findItemForDirectory(
                        target, findFavourites))
                    return match;
        return nullptr;
    }

private:
    juce::File directory;
    std::function<void(const juce::File&, bool)> onSelected;
    std::function<void(const juce::File&, bool, juce::Point<int>)> onContext;
    bool isFavouriteItem = false;
};

namespace
{
void setParameterActualValue(juce::RangedAudioParameter* parameter,
                             float actualValue)
{
    if (parameter == nullptr)
        return;
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(parameter->convertTo0to1(actualValue));
    parameter->endChangeGesture();
}
}

class VortexAudioProcessorEditor::SequencerPanel final
    : public juce::Component
{
public:
    class StepGrid final : public juce::Component,
                           public juce::SettableTooltipClient
    {
    public:
        StepGrid(VortexAudioProcessor& audioProcessor,
                 LookAndFeel& sharedLookAndFeelToUse,
                 LookAndFeel& compactLookAndFeelToUse,
                 std::function<void(const juce::String&)> helpCallback, int bank)
            : processor(audioProcessor), bankIndex(bank),
              sharedPopupLookAndFeel(sharedLookAndFeelToUse),
              compactPopupLookAndFeel(compactLookAndFeelToUse), stepHelp(std::move(helpCallback))
        {
            for (int step = 0; step < vortex::sequencer::stepCount; ++step)
            {
                steps[static_cast<size_t>(step)]
                    = processor.parameters.getParameter(
                        vortex::sequencer::stepParameterId(step, bankIndex));
                gateSteps[static_cast<size_t>(step)]
                    = processor.parameters.getParameter(
                        vortex::sequencer::gateStepParameterId(step));
            }
            masterPower = processor.parameters.getRawParameterValue("sequencerMasterEnabled");
            bankPower = processor.parameters.getRawParameterValue(vortex::sequencer::bankId("sequencerEnabled", bankIndex));
            gateModeValue = processor.parameters.getRawParameterValue("sequencerGateMode");
            start = processor.parameters.getRawParameterValue(vortex::sequencer::bankId("sequencerStart", bankIndex));
            end = processor.parameters.getRawParameterValue(vortex::sequencer::bankId("sequencerEnd", bankIndex));
            peak = processor.parameters.getRawParameterValue(vortex::sequencer::bankId("sequencerPeak", bankIndex));
            move = processor.parameters.getRawParameterValue(vortex::sequencer::bankId("sequencerMove", bankIndex));
            attack = processor.parameters.getRawParameterValue(
                vortex::sequencer::bankId("sequencerAttack", bankIndex));
            release = processor.parameters.getRawParameterValue(
                vortex::sequencer::bankId("sequencerRelease", bankIndex));
            setMouseCursor(juce::MouseCursor::NormalCursor);
            setTooltip("Click or drag vertically to set the sequencer steps; scroll to adjust; hold Shift before dragging or scrolling for fine adjustment");
        }

        void setAccent(juce::Colour colour)
        {
            accent = colour;
            repaint();
        }

        void setPolarityMode(int newMode)
        {
            newMode = juce::jlimit(0, 2, newMode);
            if (polarityMode == newMode)
                return;

            polarityMode = newMode;
            repaint();
        }

        void paint(juce::Graphics& graphics) override
        {
            const auto whole = getLocalBounds().toFloat();
            graphics.setColour(templateTheme::ink(*this, juce::Colour(0xff10151a)));
            graphics.fillRoundedRectangle(whole, 5.0f);
            const auto graph = graphBounds();
            const float columnWidth = graph.getWidth()
                                    / vortex::sequencer::stepCount;
            const bool isBipolar = polarityMode == 1;
            const bool isNegative = polarityMode == 2;
            const int first = juce::jlimit(0, 30,
                juce::roundToInt(start != nullptr ? start->load() : 1.0f) - 1);
            const int last = juce::jlimit(first + 1, 31,
                juce::roundToInt(end != nullptr ? end->load() : 32.0f) - 1);
            // The shared gate row must remain independently visible and editable.
            const bool masterOn = masterPower != nullptr && masterPower->load() >= 0.5f;
            const bool bankOn = masterOn && bankPower != nullptr && bankPower->load() >= 0.5f;
            // Gate processing uses SEQ 1's clock and is bypassed in OFF mode.
            const bool gateOn = gateModeValue != nullptr && juce::roundToInt(gateModeValue->load()) != 3;
            const auto displaySteps = processor.getSequencerDisplaySteps(bankIndex);
            const int active = bankOn ? displaySteps.sequence : -1;
            if (! bankOn)
                graphics.beginTransparencyLayer(0.48f);

            std::array<float, vortex::sequencer::stepCount> values {};
            float patternMinimum = 1.0f;
            float patternMaximum = 0.0f;
            for (int step = 0; step < vortex::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                values[index] = steps[index] != nullptr
                    ? steps[index]->convertFrom0to1(steps[index]->getValue())
                    : 1.0f;
                patternMinimum = juce::jmin(patternMinimum, values[index]);
                patternMaximum = juce::jmax(patternMaximum, values[index]);
            }
            const float peakValue = peak != nullptr ? peak->load() : 0.0f;
            const float moveValue = move != nullptr ? move->load() : 0.0f;
            for (auto& value : values)
                value = vortex::sequencer::applyDepthOffset(
                    value, patternMinimum, patternMaximum,
                    peakValue, moveValue, isBipolar);

            const auto displayedMagnitude = [isBipolar](float canonical)
            {
                return isBipolar ? juce::jlimit(0.0f, 1.0f, canonical)
                    : juce::jlimit(0.0f, 1.0f, 2.0f * canonical - 1.0f);
            };
            const auto displayY = [graph, isBipolar, isNegative,
                                   &displayedMagnitude](float canonical)
            {
                const float displayed = displayedMagnitude(canonical);
                if (isBipolar)
                    return graph.getBottom() - graph.getHeight() * displayed;
                return isNegative ? graph.getY()
                                      + graph.getHeight() * displayed
                                  : graph.getBottom()
                                      - graph.getHeight() * displayed;
            };
            if (isBipolar)
            {
                graphics.setColour(accent.withAlpha(0.22f));
                graphics.drawHorizontalLine(
                    juce::roundToInt(graph.getCentreY()), graph.getX(),
                    graph.getRight());
            }

            graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            for (int step = 0; step < vortex::sequencer::stepCount; ++step)
            {
                const float x = graph.getX() + columnWidth * step;
                const auto cell = juce::Rectangle<float>(
                    x, graph.getY(), columnWidth, graph.getHeight());
                if ((step / 4) % 2 != 0)
                {
                    graphics.setColour(templateTheme::ink(*this, juce::Colour(0x0dffffff)));
                    graphics.fillRect(cell);
                }
                if (step == active)
                {
                    graphics.setColour(accent.withAlpha(0.22f));
                    graphics.fillRect(cell);
                }
                const float displayed = displayedMagnitude(
                    values[static_cast<size_t>(step)]);
                graphics.setColour(accent.withAlpha(
                    step == active ? 0.95f : 0.68f));
                if (isBipolar)
                {
                    const float y = graph.getBottom()
                                  - graph.getHeight() * displayed;
                    graphics.fillRect(x + 1.0f,
                        juce::jmin(y, graph.getCentreY()),
                        juce::jmax(1.0f, columnWidth - 2.0f),
                        std::abs(y - graph.getCentreY()));
                }
                else
                {
                    const float y = displayY(values[static_cast<size_t>(step)]);
                    graphics.fillRect(x + 1.0f,
                        isNegative ? graph.getY() : y,
                        juce::jmax(1.0f, columnWidth - 2.0f),
                        juce::jmax(0.0f, graph.getHeight() * displayed));
                }
                graphics.setColour(templateTheme::ink(*this, juce::Colour(0x553b4650)));
                graphics.drawVerticalLine(juce::roundToInt(x + columnWidth),
                                           graph.getY(), graph.getBottom());
            }

            const float attackValue = juce::jlimit(
                0.0f, 1.0f, attack != nullptr ? attack->load() : 0.0f);
            const float releaseValue = juce::jlimit(
                0.0f, 1.0f, release != nullptr ? release->load() : 0.0f);
            juce::Path envelope;
            constexpr int pointsPerStep = 16;
            for (int step = 0; step < vortex::sequencer::stepCount; ++step)
            {
                const int previous = (step - 1
                    + vortex::sequencer::stepCount)
                    % vortex::sequencer::stepCount;
                for (int point = 0; point <= pointsPerStep; ++point)
                {
                    const float position = static_cast<float>(point)
                                         / static_cast<float>(pointsPerStep);
                    const float value = vortex::sequencer::transition(
                        values[static_cast<size_t>(previous)],
                        values[static_cast<size_t>(step)], position,
                        attackValue, releaseValue);
                    const float x = graph.getX() + columnWidth
                        * (static_cast<float>(step) + position);
                    const float y = displayY(value);
                    if (step == 0 && point == 0)
                        envelope.startNewSubPath(x, y);
                    else
                        envelope.lineTo(x, y);
                }
            }
            graphics.setColour(templateTheme::ink(*this, juce::Colour(0xb0000000)));
            graphics.strokePath(envelope, juce::PathStrokeType(3.2f));
            graphics.setColour(accent.brighter(0.50f));
            graphics.strokePath(envelope, juce::PathStrokeType(1.35f));
            for (int step = 0; step < vortex::sequencer::stepCount; ++step)
            {
                if (step >= first && step <= last)
                    continue;
                const float x = graph.getX() + columnWidth * step;
                graphics.setColour(templateTheme::ink(*this, juce::Colour(0xb0101419)));
                graphics.fillRect(x, graph.getY(), columnWidth,
                                  graph.getHeight());
            }
            graphics.setColour(accent.withAlpha(0.72f));
            graphics.drawRoundedRectangle(graph, 4.0f, 1.1f);
            if (! bankOn)
                graphics.endTransparencyLayer();
            graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            graphics.setColour(bankOn ? templateTheme::ink(*this, knobLabelColour)
                                      : sequencerDisabledText(*this));
            for (int step = 0; step < vortex::sequencer::stepCount; step += 4)
                graphics.drawText(juce::String(step + 1),
                    juce::roundToInt(graph.getX() + columnWidth * step), 0,
                    juce::roundToInt(columnWidth * 4.0f), 12,
                    juce::Justification::centredLeft);

            if (! gateOn)
                graphics.beginTransparencyLayer(0.48f);
            const auto gateColour = processor.sequencerColour(0);
            const int gateActive = gateOn ? displaySteps.gate : -1;
            const int gateFirst = juce::jlimit(0, 30, juce::roundToInt(processor.parameters.getRawParameterValue("sequencerStart")->load()) - 1);
            const int gateLast = juce::jlimit(gateFirst + 1, 31, juce::roundToInt(processor.parameters.getRawParameterValue("sequencerEnd")->load()) - 1);
            const auto gateRow = gateBounds();
            const float gateColumnWidth = gateRow.getWidth()
                                        / vortex::sequencer::stepCount;
            for (int step = 0; step < vortex::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                const float x = gateRow.getX() + gateColumnWidth * step;
                const auto cell = juce::Rectangle<float>(
                    x + 1.0f, gateRow.getY(),
                    juce::jmax(1.0f, gateColumnWidth - 2.0f),
                    gateRow.getHeight());
                const auto mode = gateSteps[index] != nullptr
                    ? vortex::sequencer::gateStepModeFromChoice(
                        gateSteps[index]->convertFrom0to1(
                            gateSteps[index]->getValue()))
                    : vortex::sequencer::GateStepMode::rest;
                const auto cellAccent = gateColour.withAlpha(
                    step == gateActive ? 0.95f : 0.72f);

                graphics.setColour(templateTheme::ink(*this, juce::Colour(0xff111820)));
                graphics.fillRoundedRectangle(cell, 2.0f);
                if (mode == vortex::sequencer::GateStepMode::shortStep)
                {
                    auto fill = cell.reduced(2.0f);
                    fill.setWidth(fill.getWidth() * 0.5f);
                    graphics.setColour(cellAccent);
                    graphics.fillRoundedRectangle(fill, 1.5f);
                }
                else if (mode == vortex::sequencer::GateStepMode::longStep
                         || mode == vortex::sequencer::GateStepMode::rest)
                {
                    graphics.setColour(cellAccent);
                    graphics.fillRoundedRectangle(cell.reduced(2.0f), 1.5f);
                    if (mode == vortex::sequencer::GateStepMode::rest)
                    {
                        const auto centre = cell.getCentre();
                        const float halfWidth = cell.getWidth() * 0.22f;
                        const float halfHeight = cell.getHeight() * 0.19f;
                        juce::Path arrow;
                        arrow.startNewSubPath(centre.x - halfWidth, centre.y);
                        arrow.lineTo(centre.x + halfWidth, centre.y);
                        arrow.startNewSubPath(centre.x + halfWidth, centre.y);
                        arrow.lineTo(centre.x + halfWidth - halfHeight,
                                     centre.y - halfHeight);
                        arrow.startNewSubPath(centre.x + halfWidth, centre.y);
                        arrow.lineTo(centre.x + halfWidth - halfHeight,
                                     centre.y + halfHeight);
                        graphics.setColour(templateTheme::ink(*this, juce::Colour(0xff10151a))
                                               .withAlpha(0.88f));
                        graphics.strokePath(
                            arrow, juce::PathStrokeType(1.25f));
                    }
                }

                graphics.setColour(
                    mode == vortex::sequencer::GateStepMode::off
                        ? templateTheme::ink(*this, knobTrackColour) : cellAccent.brighter(0.18f));
                graphics.drawRoundedRectangle(
                    cell, 2.0f, step == gateActive ? 1.4f : 0.8f);
                if (step < gateFirst || step > gateLast)
                {
                    graphics.setColour(templateTheme::ink(*this, juce::Colour(0xb0101419)));
                    graphics.fillRoundedRectangle(cell, 2.0f);
                }
            }
            if (! gateOn)
                graphics.endTransparencyLayer();
        }

        void mouseDown(const juce::MouseEvent& event) override
        {
            if (event.mods.isPopupMenu())
            {
                if (gateBounds().contains(event.position))
                    showGateMenu();
                else
                    showPatternMenu();
                return;
            }
            lastEditedCell = -1;
            fineStepIndex = -1;
            editingGateRow = gateBounds().contains(event.position);
            if (editingGateRow)
            {
                cycleGateMode(event.position);
                return;
            }
            const auto graph = graphBounds();
            if (event.mods.isShiftDown() && graph.contains(event.position))
            {
                const int step = stepAt(event.position, graph);
                if (auto* parameter = steps[static_cast<std::size_t>(step)])
                {
                    fineStepIndex = step;
                    fineStepAnchor = event.position;
                    fineStepStart = parameter->convertFrom0to1(parameter->getValue());
                    updateStepHelp(event.position);
                }
                return;
            }
            editAt(event.position);
        }

        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (editingGateRow)
                return;
            if (fineStepIndex >= 0)
            {
                // Relative precision edit of the selected step, without an
                // absolute jump on mouse-down or editing neighbouring steps.
                const float height = juce::jmax(1.0f, graphBounds().getHeight());
                const float direction = polarityMode == 2 ? -1.0f : 1.0f;
                const float span = polarityMode == 1 ? 1.0f : 0.5f;
                const float minimum = polarityMode == 1 ? 0.0f : 0.5f;
                const float delta = direction * span * 0.2f
                    * (fineStepAnchor.y - event.position.y) / height;
                setParameterActualValue(steps[static_cast<std::size_t>(fineStepIndex)],
                    juce::jlimit(minimum, 1.0f, fineStepStart + delta));
                updateStepHelp(fineStepAnchor);
                repaint();
                return;
            }
            editAt(event.position);
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            lastEditedCell = -1;
            fineStepIndex = -1;
            editingGateRow = false;
        }

        void mouseEnter(const juce::MouseEvent& event) override
        {
            updateStepHelp(event.position);
        }

        void mouseMove(const juce::MouseEvent& event) override
        {
            updateStepHelp(event.position);
        }

        void mouseWheelMove(const juce::MouseEvent& event,
                            const juce::MouseWheelDetails& wheel) override
        {
            const auto graph = graphBounds();
            if (! graph.contains(event.position) || wheel.deltaY == 0.0f)
                return;
            const int step = stepAt(event.position, graph);
            auto* parameter = steps[static_cast<std::size_t>(step)];
            if (parameter == nullptr) return;
            const float minimum = polarityMode == 1 ? 0.0f : 0.5f;
            // Wheel movement follows the visible bar edge in every polarity.
            const float direction = polarityMode == 2 ? -1.0f : 1.0f;
            const float delta = direction * (wheel.deltaY > 0.0f ? 1.0f : -1.0f)
                * (event.mods.isShiftDown() ? 0.005f : 0.025f);
            const float value = parameter->convertFrom0to1(parameter->getValue());
            setParameterActualValue(parameter, juce::jlimit(minimum, 1.0f, value + delta));
            updateStepHelp(event.position);
            repaint();
        }

        void nudge(int direction)
        {
            processor.nudgeSequencerPattern(false, direction, bankIndex);
            repaint();
        }

        void nudgeGates(int direction)
        {
            processor.nudgeSequencerPattern(true, direction);
            repaint();
        }

        std::function<void()> onSaveRequested;

    private:
        static int stepAt(juce::Point<float> position, juce::Rectangle<float> graph)
        {
            return juce::jlimit(0, vortex::sequencer::stepCount - 1,
                static_cast<int>(std::floor((position.x - graph.getX()) / graph.getWidth()
                    * vortex::sequencer::stepCount)));
        }

        void updateStepHelp(juce::Point<float> position)
        {
            const auto graph = graphBounds();
            juce::String description("Click or drag vertically to set the sequencer steps; scroll to adjust; hold Shift before dragging or scrolling for fine adjustment");
            if (graph.contains(position))
            {
                const int step = stepAt(position, graph);
                if (auto* parameter = steps[static_cast<std::size_t>(step)])
                {
                    const float canonical = parameter->convertFrom0to1(parameter->getValue());
                    const float value = polarityMode == 1 ? (2.0f * canonical - 1.0f)
                        : juce::jmax(0.0f, 2.0f * canonical - 1.0f) * (polarityMode == 2 ? -1.0f : 1.0f);
                    description += " | Step " + juce::String(step + 1) + ": " + juce::String(value * 100.0f, 1) + "%";
                }
            }
            setTooltip(description);
            if (stepHelp != nullptr) stepHelp(parameterHelp("Steps", description));
        }

        juce::Rectangle<float> graphBounds() const
        {
            const auto gate = gateBounds();
            auto graph = getLocalBounds().toFloat().reduced(5.0f)
                .withTrimmedTop(12.0f);
            graph.setBottom(gate.getY() - 4.0f);
            return graph;
        }

        juce::Rectangle<float> gateBounds() const
        {
            const auto inner = getLocalBounds().toFloat().reduced(5.0f);
            const float columnWidth = inner.getWidth()
                                    / vortex::sequencer::stepCount;
            const float height = juce::jmax(
                8.0f, std::floor(columnWidth * 0.60f));
            return { inner.getX(), inner.getBottom() - height,
                     inner.getWidth(), height };
        }

        void cycleGateMode(juce::Point<float> position)
        {
            const auto row = gateBounds();
            const int step = juce::jlimit(
                0, vortex::sequencer::stepCount - 1,
                static_cast<int>(std::floor(
                    (position.x - row.getX()) / row.getWidth()
                        * vortex::sequencer::stepCount)));
            auto* parameter = gateSteps[static_cast<size_t>(step)];
            if (parameter == nullptr)
                return;
            const int current = static_cast<int>(
                vortex::sequencer::gateStepModeFromChoice(
                    parameter->convertFrom0to1(parameter->getValue())));
            const int next = (current + 1)
                % (static_cast<int>(
                    vortex::sequencer::GateStepMode::rest) + 1);
            setParameterActualValue(parameter, static_cast<float>(next));
            repaint();
        }

        void editAt(juce::Point<float> position)
        {
            const auto graph = graphBounds();
            if (! graph.contains(position))
                return;
            const float column = (position.x - graph.getX()) / graph.getWidth()
                               * vortex::sequencer::stepCount;
            const int step = juce::jlimit(0,
                vortex::sequencer::stepCount - 1,
                static_cast<int>(std::floor(column)));
            const bool isBipolar = polarityMode == 1;
            const bool isNegative = polarityMode == 2;
            const float displayed = isBipolar
                ? juce::jlimit(0.0f, 1.0f,
                    (graph.getBottom() - position.y) / graph.getHeight())
                : juce::jlimit(0.0f, 1.0f,
                    (isNegative ? position.y - graph.getY()
                                : graph.getBottom() - position.y)
                        / graph.getHeight());
            const float canonical = isBipolar
                ? displayed : 0.5f + 0.5f * displayed;
            setParameterActualValue(steps[static_cast<size_t>(step)],
                                    canonical);
            lastEditedCell = step;
            updateStepHelp(position);
            repaint();
        }

        void showPatternMenu()
        {
            compactPopupLookAndFeel.setPopupBorderColour(
                sharedPopupLookAndFeel.getPopupBorderColour());
            juce::PopupMenu menu;
            menu.setLookAndFeel(&compactPopupLookAndFeel);
            menu.addItem(1, "Zero");
            menu.addItem(2, "Max");
            menu.addItem(3, "Min");
            menu.addItem(4, "Random");
            menu.addSeparator();
            menu.addItem(5, "Reset");
            menu.addItem(6, "Save Sequence...");
            menu.addSeparator();
            menu.addItem(7, "Copy");
            menu.addItem(8, "Paste", clipboardValid);
            const juce::Component::SafePointer<StepGrid> safeThis(this);
            menu.showMenuAsync(
                juce::PopupMenu::Options()
                    .withTargetComponent(this)
                    .withMinimumWidth(128)
                    .withStandardItemHeight(20),
                [safeThis](int result)
                {
                    if (safeThis == nullptr || result == 0)
                        return;
                    auto& grid = *safeThis;
                    const bool isBipolar = grid.polarityMode == 1;
                    if (result >= 1 && result <= 4)
                    {
                        juce::Random random;
                        for (auto* parameter : grid.steps)
                        {
                            const float value = result == 1 ? 0.5f
                                : result == 2 ? 1.0f
                                : result == 3 ? (isBipolar ? 0.0f : 0.5f)
                                : (isBipolar ? random.nextFloat()
                                             : 0.5f
                                                 + 0.5f * random.nextFloat());
                            setParameterActualValue(parameter, value);
                        }
                    }
                    else if (result == 5)
                    {
                        for (int step = 0;
                             step < vortex::sequencer::stepCount; ++step)
                        {
                            auto* parameter = grid.steps[static_cast<size_t>(step)];
                            const auto saved = grid.processor.getSavedParameterValue(
                                vortex::sequencer::stepParameterId(step, grid.bankIndex));
                            const float value = saved.has_value()
                                ? *saved
                                : parameter->convertFrom0to1(
                                      parameter->getDefaultValue());
                            setParameterActualValue(parameter, value);
                        }
                    }
                    else if (result == 6
                             && grid.onSaveRequested != nullptr)
                    {
                        grid.onSaveRequested();
                    }
                    else if (result == 7)
                    {
                        for (size_t index = 0; index < grid.steps.size(); ++index)
                            clipboard[index]
                                = grid.steps[index]->convertFrom0to1(
                                    grid.steps[index]->getValue());
                        clipboardValid = true;
                    }
                    else if (result == 8 && clipboardValid)
                    {
                        for (size_t index = 0; index < grid.steps.size(); ++index)
                            setParameterActualValue(grid.steps[index],
                                                    clipboard[index]);
                    }
                    grid.repaint();
                });
        }

        void showGateMenu()
        {
            compactPopupLookAndFeel.setPopupBorderColour(
                sharedPopupLookAndFeel.getPopupBorderColour());
            juce::PopupMenu menu;
            menu.setLookAndFeel(&compactPopupLookAndFeel);
            menu.addItem(1, "Short");
            menu.addItem(2, "Long");
            menu.addItem(3, "Rest");
            menu.addItem(4, "Off");
            menu.addItem(5, "Random");
            menu.addSeparator();
            menu.addItem(6, "Reset");
            menu.addSeparator();
            menu.addItem(7, "Copy");
            menu.addItem(8, "Paste", gateClipboardValid);
            const juce::Component::SafePointer<StepGrid> safeThis(this);
            menu.showMenuAsync(
                juce::PopupMenu::Options()
                    .withTargetComponent(this)
                    .withMinimumWidth(128)
                    .withStandardItemHeight(20),
                [safeThis](int result)
                {
                    if (safeThis == nullptr || result == 0)
                        return;
                    auto& grid = *safeThis;
                    if (result >= 1 && result <= 4)
                    {
                        const std::array<vortex::sequencer::GateStepMode, 4>
                            modes
                            {
                                vortex::sequencer::GateStepMode::shortStep,
                                vortex::sequencer::GateStepMode::longStep,
                                vortex::sequencer::GateStepMode::rest,
                                vortex::sequencer::GateStepMode::off
                            };
                        const auto mode = modes[static_cast<size_t>(result - 1)];
                        for (auto* parameter : grid.gateSteps)
                            setParameterActualValue(
                                parameter, static_cast<float>(mode));
                    }
                    else if (result == 5)
                    {
                        juce::Random random;
                        for (auto* parameter : grid.gateSteps)
                            setParameterActualValue(parameter,
                                static_cast<float>(random.nextInt(4)));
                    }
                    else if (result == 6)
                    {
                        for (int step = 0;
                             step < vortex::sequencer::stepCount; ++step)
                        {
                            auto* parameter = grid.gateSteps[
                                static_cast<size_t>(step)];
                            const auto saved = grid.processor
                                .getSavedParameterValue(
                                    vortex::sequencer::gateStepParameterId(
                                        step));
                            const float value = saved.has_value()
                                ? *saved
                                : parameter->convertFrom0to1(
                                      parameter->getDefaultValue());
                            setParameterActualValue(parameter, value);
                        }
                    }
                    else if (result == 7)
                    {
                        for (size_t index = 0;
                             index < grid.gateSteps.size(); ++index)
                            gateClipboard[index] = grid.gateSteps[index]
                                ->convertFrom0to1(
                                    grid.gateSteps[index]->getValue());
                        gateClipboardValid = true;
                    }
                    else if (result == 8 && gateClipboardValid)
                    {
                        for (size_t index = 0;
                             index < grid.gateSteps.size(); ++index)
                            setParameterActualValue(grid.gateSteps[index],
                                                    gateClipboard[index]);
                    }
                    grid.repaint();
                });
        }

        VortexAudioProcessor& processor;
        const int bankIndex;
        LookAndFeel& sharedPopupLookAndFeel;
        LookAndFeel& compactPopupLookAndFeel;
        std::function<void(const juce::String&)> stepHelp;
        std::array<juce::RangedAudioParameter*,
                   vortex::sequencer::stepCount> steps {};
        std::array<juce::RangedAudioParameter*,
                   vortex::sequencer::stepCount> gateSteps {};
        std::atomic<float>* masterPower = nullptr;
        std::atomic<float>* bankPower = nullptr;
        std::atomic<float>* gateModeValue = nullptr;
        std::atomic<float>* start = nullptr;
        std::atomic<float>* end = nullptr;
        std::atomic<float>* peak = nullptr;
        std::atomic<float>* move = nullptr;
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* release = nullptr;
        juce::Colour accent { controlAccentColour };
        int polarityMode = 0;
        int lastEditedCell = -1;
        int fineStepIndex = -1;
        juce::Point<float> fineStepAnchor;
        float fineStepStart = 0.5f;
        bool editingGateRow = false;
        inline static std::array<float,
                                 vortex::sequencer::stepCount> clipboard {};
        inline static bool clipboardValid = false;
        inline static std::array<float,
                                 vortex::sequencer::stepCount>
            gateClipboard {};
        inline static bool gateClipboardValid = false;
    };

    class TargetList final : public juce::Component,
                             public juce::DragAndDropTarget,
                             public juce::SettableTooltipClient
    {
    public:
        TargetList(VortexAudioProcessor& audioProcessor,
                   std::function<void(const juce::String&)> helpCallback,
                   std::function<juce::Colour()> themeAccentProvider, int bank)
            : processor(audioProcessor), bankIndex(bank), showHelp(std::move(helpCallback)),
              getThemeAccent(std::move(themeAccentProvider))
        {
            for (int slot = 0; slot < vortex::sequencer::targetSlotCount;
                 ++slot)
            {
                choices[static_cast<size_t>(slot)]
                    = processor.parameters.getParameter(
                        choiceId(slot));
                enabled[static_cast<size_t>(slot)]
                    = processor.parameters.getParameter(
                        enabledId(slot));
                depths[static_cast<size_t>(slot)]
                    = processor.parameters.getParameter(
                        depthId(slot));
                phases[static_cast<size_t>(slot)]
                    = isEnv() ? nullptr : processor.parameters.getParameter(
                        vortex::sequencer::targetPhaseParameterId(slot, bankIndex));
            }
            setName("Targets");
            setTooltip(isEnv()?"Drop an effect parameter here. Bipolar target Depth.":"Drop a parameter label here. Left dial: Depth; right dial: Phase.");
        }

        void visitMidiTargetDials(const std::function<void(juce::Component&, const juce::String&, juce::Rectangle<int>, bool)>& visit)
        {
            const auto slots = assignedSlots();
            for (int row = 0; row < visibleRowCount() && row + firstVisibleRow < static_cast<int>(slots.size()); ++row)
            {
                const int slot = slots[static_cast<std::size_t>(row + firstVisibleRow)];
                visit(*this, depthId(slot), dialBounds(row, false), true);
                if(isEnv()) visit(*this,enabledId(slot), {8,26+row*rowHeight,6,6},true);
                if (!isEnv()) visit(*this, vortex::sequencer::targetPhaseParameterId(slot, bankIndex), dialBounds(row, true), true);
            }
        }

        bool isInterestedInDragSource(const SourceDetails& details) override
        {
            const auto description = details.description.toString();
            if (!description.startsWith(sequencerTargetDragPrefix)) return false;
            const int choice=vortex::sequencer::targetChoiceForParameter(description.fromFirstOccurrenceOf(sequencerTargetDragPrefix,false,false));
            return isEnv() ? vortex::sequencer::isEnvelopeDestination(choice) : choice>0;
        }

        void itemDragEnter(const SourceDetails&) override
        {
            dragOver = true;
            repaint();
        }

        void itemDragExit(const SourceDetails&) override
        {
            dragOver = false;
            repaint();
        }

        ~TargetList() override
        {
            closingTargetList = true;
            if(draggedDialParameter!=nullptr) draggedDialParameter->endChangeGesture();
            if (targetDialog != nullptr)
            {
                targetDialog->exitModalState(0);
                targetDialog->setLookAndFeel(nullptr);
                targetDialog.reset();
            }
        }

        void itemDropped(const SourceDetails& details) override
        {
            dragOver = false;
            repaint();
            if (targetDialog != nullptr) return;
            const int requested = vortex::sequencer::targetChoiceForParameter(
                details.description.toString().fromFirstOccurrenceOf(
                    sequencerTargetDragPrefix, false, false));
            if (isEnv())
            {
                if (!processor.isEnvelopeTargetAssigned(requested) && !processor.addEnvelopeTarget(requested))
                    showTargetNotice("Envelope destination unavailable or all 16 slots are occupied.");
                repaint(); return;
            }
            using dca::targetOwnership::DropKind;
            const auto plan = processor.planSequencerTargetDrop(requested, bankIndex);
            switch (plan.kind)
            {
                case DropKind::unchanged: return;
                case DropKind::full:
                    showTargetNotice("SEQ " + juce::String(bankIndex + 1)
                        + " has no free target slots. No target assignments were changed.");
                    return;
                case DropKind::move: confirmTargetMove(requested, plan.source); return;
                case DropKind::add:
                    if (!processor.commitSequencerTargetDrop(requested, bankIndex, plan.source))
                        showTargetNotice("The target assignments changed. Please drop the parameter again.");
                    repaint();
                    return;
                default:
                    if (requested > 0) showTargetNotice("The target assignments are invalid. No target was changed.");
                    return;
            }
        }

        void paint(juce::Graphics& graphics) override
        {
            const bool bankDimmed = sequencerDimmed(*this);
            const auto dimInk = [bankDimmed](juce::Colour colour)
            { return bankDimmed ? colour.withMultipliedAlpha(sequencerDisabledOpacity) : colour; };
            graphics.setColour(dimInk(templateTheme::ink(*this, juce::Colour(0xff10151a))));
            graphics.fillRoundedRectangle(getLocalBounds().toFloat(), 5.0f);
            graphics.setColour(dimInk(dragOver
                ? listColour().brighter(0.25f)
                : listColour().withAlpha(0.65f)));
            graphics.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f),
                                           5.0f, dragOver ? 2.0f : 1.0f);
            graphics.setColour(bankDimmed ? sequencerDisabledText(*this) : templateTheme::ink(*this, knobLabelColour));
            graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            graphics.drawText(isEnv() ? "ENV TARGETS" : "TARGETS", 5, 3, getWidth() - 10, 14,
                              juce::Justification::centred);
            graphics.setColour(dimInk(templateTheme::ink(*this, knobIndicatorColour)));
            graphics.setFont(juce::FontOptions(12.5f, juce::Font::bold));
            if (!isEnv()) graphics.drawText("!!!", randomButtonBounds(),
                              juce::Justification::centred, false);
            const auto slots = assignedSlots();
            const auto depthColour = getThemeAccent();
            if (slots.empty())
            {
                graphics.setColour(bankDimmed ? sequencerDisabledText(*this) : templateTheme::ink(*this, knobLabelColour).darker(0.25f));
                graphics.setFont(juce::FontOptions(10.5f));
                graphics.drawFittedText("DROP PARAMETER LABELS HERE",
                    8, 28, getWidth() - 16, getHeight() - 36,
                    juce::Justification::centred, 2);
                return;
            }
            const int visibleRows = juce::jmax(1, (getHeight() - 20) / rowHeight);
            const int maximumFirst = juce::jmax(
                0, static_cast<int>(slots.size()) - visibleRows);
            firstVisibleRow = juce::jlimit(0, maximumFirst, firstVisibleRow);
            for (int visibleRow = 0;
                 visibleRow < visibleRows
                    && firstVisibleRow + visibleRow
                        < static_cast<int>(slots.size());
                 ++visibleRow)
            {
                const int slot = slots[static_cast<size_t>(
                    firstVisibleRow + visibleRow)];
                const int y = 20 + visibleRow * rowHeight;
                const bool isEnabled = enabledForSlot(slot);
                graphics.setColour(dimInk(isEnabled
                                             ? listColour().withAlpha(0.18f)
                                             : templateTheme::ink(*this, juce::Colour(0xff171c21))));
                graphics.fillRoundedRectangle(4.0f, static_cast<float>(y),
                    static_cast<float>(getWidth() - 8),
                    static_cast<float>(rowHeight - 2), 2.5f);
                graphics.setColour(dimInk(isEnabled ? listColour()
                                             : templateTheme::ink(*this, knobTrackColour)));
                graphics.fillEllipse(8.0f, static_cast<float>(y + 6), 6.0f, 6.0f);

                const float rowAlpha = isEnabled ? 1.0f : 0.42f;
                for (const bool phaseDial : { false, true })
                {
                    if (isEnv() && phaseDial) continue;
                    const auto knob = dialBounds(visibleRow, phaseDial).toFloat();
                    graphics.setColour(dimInk(templateTheme::ink(*this, juce::Colour(0xff090c0f)).withMultipliedAlpha(
                        rowAlpha)));
                    graphics.fillEllipse(knob);
                    graphics.setColour(dimInk(depthColour.withAlpha(
                        0.42f * rowAlpha)));
                    graphics.drawEllipse(knob.reduced(0.5f), 1.0f);
                    const float amount = dialValue(slot, phaseDial);
                    if (isEnv() ? std::abs(amount-0.5f)>0.0001f : amount > 0.0001f)
                    {
                        constexpr float startAngle =
                            juce::MathConstants<float>::pi * 1.20f;
                        constexpr float arcLength =
                            juce::MathConstants<float>::pi * 1.60f;
                        juce::Path arc;
                        const auto arcBounds = knob.reduced(2.5f);
                        arc.addCentredArc(
                            arcBounds.getCentreX(), arcBounds.getCentreY(),
                            arcBounds.getWidth() * 0.5f,
                            arcBounds.getHeight() * 0.5f, 0.0f,
                            isEnv()?startAngle+arcLength*juce::jmin(0.5f,amount):startAngle,
                            startAngle + arcLength * (isEnv()?juce::jmax(0.5f,amount):amount), true);
                        graphics.setColour(dimInk(depthColour.withAlpha(
                            0.90f * rowAlpha)));
                        graphics.strokePath(
                            arc, juce::PathStrokeType(
                                1.7f, juce::PathStrokeType::curved,
                                juce::PathStrokeType::rounded));
                    }

                }
                graphics.setColour(bankDimmed ? sequencerDisabledText(*this)
                    : (isEnabled ? templateTheme::ink(*this, knobValueColour)
                                 : templateTheme::ink(*this, knobLabelColour).darker(0.35f)));
                graphics.setFont(juce::FontOptions(10.5f,
                    isEnabled ? juce::Font::bold : juce::Font::plain));
                graphics.drawFittedText(vortex::sequencer::targetName(choiceForSlot(slot)),
                    isEnv()?38:58, y + 1, getWidth() - (isEnv()?61:81),
                    rowHeight - 4, juce::Justification::centredLeft, 1);
                graphics.setColour(dimInk(templateTheme::ink(*this, knobLabelColour)));
                const float closeX = static_cast<float>(getWidth() - 12);
                const float closeY = static_cast<float>(y)
                                   + 0.5f * static_cast<float>(rowHeight - 2);
                graphics.drawLine(closeX - 3.0f, closeY - 3.0f,
                                  closeX + 3.0f, closeY + 3.0f, 1.25f);
                graphics.drawLine(closeX + 3.0f, closeY - 3.0f,
                                  closeX - 3.0f, closeY + 3.0f, 1.25f);
            }
            if (canScrollUp())
            {
                graphics.setColour(dimInk(listColour()));
                const auto bounds = scrollUpBounds().toFloat();
                const auto centre = bounds.getCentre();
                graphics.drawLine(centre.x - 4.0f, centre.y + 2.0f,
                                  centre.x, centre.y - 2.0f, 1.6f);
                graphics.drawLine(centre.x, centre.y - 2.0f,
                                  centre.x + 4.0f, centre.y + 2.0f, 1.6f);
            }
            if (canScrollDown())
            {
                graphics.setColour(dimInk(listColour()));
                const auto bounds = scrollDownBounds().toFloat();
                const auto centre = bounds.getCentre();
                graphics.drawLine(centre.x - 4.0f, centre.y - 2.0f,
                                  centre.x, centre.y + 2.0f, 1.6f);
                graphics.drawLine(centre.x, centre.y + 2.0f,
                                  centre.x + 4.0f, centre.y - 2.0f, 1.6f);
            }
        }

        void mouseDown(const juce::MouseEvent& event) override
        {
            if (event.mods.isMiddleButtonDown())
            {
                resetDial(event, true);
                return;
            }
            if (!event.mods.isLeftButtonDown()) return;
            if (!isEnv() && randomButtonBounds().contains(event.getPosition()))
            {
                randomiseTargets();
                return;
            }
            if (canScrollUp() && scrollUpBounds().contains(event.getPosition()))
            {
                --firstVisibleRow;
                repaint();
                return;
            }
            if (canScrollDown()
                && scrollDownBounds().contains(event.getPosition()))
            {
                ++firstVisibleRow;
                repaint();
                return;
            }
            if (event.y < 20)
                return;
            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const auto slots = assignedSlots();
            if (! juce::isPositiveAndBelow(row,
                                           static_cast<int>(slots.size())))
                return;
            const int slot = slots[static_cast<size_t>(row)];
            const int visibleRow = row - firstVisibleRow;
            const int dial = dialAt(visibleRow, event.getPosition());
            if (dial >= 0)
            {
                draggingPhase = dial == 1;
                draggedDialParameter = dialParameter(slot, draggingPhase);
                if (draggedDialParameter != nullptr)
                {
                    dragStartDialValue = dialValue(slot, draggingPhase);
                    dragStartY = event.y;
                    dialDragSensitivity = event.mods.isShiftDown() ? 600.0f : 120.0f;
                    draggedDialParameter->beginChangeGesture();
                }
            }
            else if (dialBounds(visibleRow, false).contains(event.getPosition())
                     || (!isEnv() && dialBounds(visibleRow, true).contains(event.getPosition())))
                return; // Empty corners are neither the knob nor the target row.
            else if (event.x >= getWidth() - 24)
                { if (isEnv()) processor.removeEnvelopeTarget(slot); else processor.removeSequencerTarget(bankIndex, slot); }
            else
                setParameterActualValue(enabled[static_cast<size_t>(slot)],
                                        enabledForSlot(slot) ? 0.0f : 1.0f);
            repaint();
        }

        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (draggedDialParameter == nullptr)
                return;

            float value = juce::jlimit(
                0.0f, 1.0f,
                dragStartDialValue
                    + static_cast<float>(dragStartY - event.y) / dialDragSensitivity);
            if (isEnv())
                value=static_cast<float>(dca::centreDetent::snap(value,0.5,
                    draggedDialParameter->getValue(),value,0.5,
                    dialDragSensitivity>120?dca::centreDetent::Interaction::fineDrag:dca::centreDetent::Interaction::drag));
            draggedDialParameter->setValueNotifyingHost(
                draggedDialParameter->convertTo0to1(value));
            setDialTooltip(draggedDialParameter->convertFrom0to1(draggedDialParameter->getValue()), draggingPhase);
            repaint();
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            if (draggedDialParameter != nullptr)
            {
                draggedDialParameter->endChangeGesture();
                draggedDialParameter = nullptr;
            }
        }

        void mouseDoubleClick(const juce::MouseEvent& event) override
        {
            if (event.mods.isLeftButtonDown() && !event.mods.isMiddleButtonDown() && !event.mods.isRightButtonDown())
                resetDial(event, false);
        }

        void resetDial(const juce::MouseEvent& event, bool init)
        {
            if (! isEnabled())
                return;
            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const auto slots = assignedSlots();
            if (event.y < 20
                || ! juce::isPositiveAndBelow(
                    row, static_cast<int>(slots.size())))
                return;

            const int visibleRow = row - firstVisibleRow;
            const int dial = dialAt(visibleRow, event.getPosition());
            if (dial < 0)
                return;
            const bool phaseDial = dial == 1;
            const int slot = slots[static_cast<size_t>(row)];
            auto* parameter = dialParameter(slot, phaseDial);
            if (parameter == nullptr)
                return;
            if (draggedDialParameter != nullptr)
            {
                draggedDialParameter->endChangeGesture();
                draggedDialParameter = nullptr;
            }
            const auto saved = init ? std::optional<float>{}
                : processor.getSavedParameterValue(phaseDial
                    ? vortex::sequencer::targetPhaseParameterId(slot, bankIndex)
                    : depthId(slot));
            const float value = saved.value_or(parameter->convertFrom0to1(parameter->getDefaultValue()));
            setParameterActualValue(parameter, value);
            setDialTooltip(parameter->convertFrom0to1(
                parameter->getValue()), phaseDial);
            repaint();
        }

        void mouseMove(const juce::MouseEvent& event) override
        {
            if (!isEnv() && randomButtonBounds().contains(event.getPosition()))
            {
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
                const auto tooltip =
                    "Randomise target assignments, enabled states and individual Depths";
                setName("Randomise Targets");
                setTooltip(tooltip);
                if (showHelp != nullptr)
                    showHelp(parameterHelp("Randomise Targets", tooltip));
                return;
            }
            if ((canScrollUp()
                    && scrollUpBounds().contains(event.getPosition()))
                || (canScrollDown()
                    && scrollDownBounds().contains(event.getPosition())))
            {
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
                const bool upwards = scrollUpBounds().contains(
                    event.getPosition());
                const auto tooltip = upwards ? "Show earlier targets"
                                             : "Show later targets";
                setName("Targets");
                setTooltip(tooltip);
                if (showHelp != nullptr)
                    showHelp(parameterHelp("Targets", tooltip));
                return;
            }

            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const auto slots = assignedSlots();
            const int visibleRow = row - firstVisibleRow;
            if (event.y >= 20
                && juce::isPositiveAndBelow(
                    row, static_cast<int>(slots.size()))
                && dialAt(visibleRow, event.getPosition()) >= 0)
            {
                setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
                const bool phaseDial = dialAt(visibleRow, event.getPosition()) == 1;
                setDialTooltip(dialValue(slots[static_cast<size_t>(row)], phaseDial), phaseDial);
            }
            else
            {
                setMouseCursor(juce::MouseCursor::NormalCursor);
                setName("Targets");
                setTooltip(isEnv()?"Drop an effect parameter here. Bipolar target Depth.":"Drop a parameter label here. Left dial: Depth; right dial: Phase.");
                if (showHelp != nullptr)
                    showHelp(parameterHelp("Targets", getTooltip()));
            }
        }

        void mouseWheelMove(const juce::MouseEvent& event,
                            const juce::MouseWheelDetails& wheel) override
        {
            const auto slots = assignedSlots();
            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const int visibleRow = row - firstVisibleRow;
            if (event.y >= 20
                && juce::isPositiveAndBelow(
                    row, static_cast<int>(slots.size()))
                && dialAt(visibleRow, event.getPosition()) >= 0)
            {
                const bool phaseDial = dialAt(visibleRow, event.getPosition()) == 1;
                auto* parameter = dialParameter(slots[static_cast<size_t>(row)], phaseDial);
                if (parameter != nullptr)
                {
                    float value = juce::jlimit(
                        0.0f, 1.0f,
                        parameter->convertFrom0to1(parameter->getValue())
                            + wheel.deltaY * (event.mods.isShiftDown() ? 0.024f : 0.12f));
                    if (isEnv()) value=static_cast<float>(dca::centreDetent::snap(value,0.5,
                        parameter->getValue(),value,0.5,dca::centreDetent::Interaction::wheel));
                    parameter->beginChangeGesture();
                    parameter->setValueNotifyingHost(
                        parameter->convertTo0to1(value));
                    parameter->endChangeGesture();
                    setDialTooltip(parameter->convertFrom0to1(parameter->getValue()), phaseDial);
                    repaint();
                }
                return;
            }

            const int visibleRows = juce::jmax(1, (getHeight() - 20) / rowHeight);
            const int maximumFirst = juce::jmax(
                0, static_cast<int>(slots.size()) - visibleRows);
            firstVisibleRow = juce::jlimit(
                0, maximumFirst,
                firstVisibleRow + (wheel.deltaY > 0.0f ? -1 : 1));
            repaint();
        }

    private:
        bool isEnv() const noexcept { return bankIndex == vortex::sequencer::envBank; }
        juce::Colour listColour() const noexcept { return isEnv()?processor.envelopeColour():processor.sequencerColour(bankIndex); }
        juce::String choiceId(int slot) const { return isEnv()?vortex::sequencer::envTargetId(slot):vortex::sequencer::targetParameterId(slot,bankIndex); }
        juce::String depthId(int slot) const { return isEnv()?vortex::sequencer::envTargetDepthId(slot):vortex::sequencer::targetDepthParameterId(slot,bankIndex); }
        juce::String enabledId(int slot) const { return isEnv()?vortex::sequencer::envTargetEnabledId(slot):vortex::sequencer::targetEnabledParameterId(slot,bankIndex); }

        void showTargetNotice(const juce::String& message)
        {
            openTargetDialog(isEnv()?"Envelope Targets":"Sequencer Targets", message, -1, {});
        }

        void confirmTargetMove(int choice, dca::targetOwnership::Location source)
        {
            const auto from = "SEQ " + juce::String(source.bank + 1);
            const auto to = "SEQ " + juce::String(bankIndex + 1);
            openTargetDialog("Move sequencer target?",
                vortex::sequencer::targetName(choice) + " is already assigned to " + from
                    + ".\n\nWould you like to move it to " + to + "?", choice, source);
        }

        void openTargetDialog(const juce::String& title, const juce::String& message,
                              int choice, dca::targetOwnership::Location source)
        {
            if (closingTargetList || targetDialog != nullptr) return;
            // Anchor the dialog to the entire plugin GUI, not the TARGETS list.
            auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>();
            auto* anchor = editor != nullptr ? static_cast<juce::Component*>(editor)
                                             : getTopLevelComponent();
            targetDialog = std::make_unique<juce::AlertWindow>(title, message,
                juce::AlertWindow::WarningIcon, anchor);
            targetDialog->setLookAndFeel(&getLookAndFeel());
            if (choice > 0)
            {
                targetDialog->addButton("Keep in SEQ " + juce::String(source.bank + 1), 0,
                    juce::KeyPress(juce::KeyPress::escapeKey, 0, 0),
                    juce::KeyPress(juce::KeyPress::returnKey, 0, 0));
                targetDialog->addButton("Move to SEQ " + juce::String(bankIndex + 1), 1);
            }
            else
                targetDialog->addButton("OK", 0, juce::KeyPress(juce::KeyPress::escapeKey, 0, 0),
                    juce::KeyPress(juce::KeyPress::returnKey, 0, 0));
            // Centre after the message and buttons have established the final size.
            targetDialog->centreAroundComponent(anchor, targetDialog->getWidth(),
                                               targetDialog->getHeight());
            const juce::Component::SafePointer<TargetList> safeThis(this);
            targetDialog->enterModalState(true, juce::ModalCallbackFunction::create(
                [safeThis, choice, source](int result)
                {
                    auto* list = safeThis.getComponent();
                    if (list == nullptr || list->closingTargetList || list->targetDialog == nullptr) return;
                    list->targetDialog->setLookAndFeel(nullptr);
                    list->targetDialog.reset();
                    if (result == 1 && choice > 0)
                    {
                        if (!list->processor.commitSequencerTargetDrop(choice, list->bankIndex, source))
                            list->showTargetNotice("The target assignments changed or the destination is full. No target was moved.");
                        list->repaint();
                    }
                }), false);
        }

        void randomiseTargets()
        {
            processor.randomiseSequencerTargets(bankIndex);
            firstVisibleRow = 0;
            repaint();
            if (showHelp != nullptr)
                showHelp("RANDOMISE TARGETS\nTarget assignments, enabled states and individual Depths were randomised using unassigned parameters.");
        }

        juce::Rectangle<int> randomButtonBounds() const
        {
            return { 0, 2, 24, 16 };
        }

        int choiceForSlot(int slot) const
        {
            auto* parameter = choices[static_cast<size_t>(slot)];
            return parameter != nullptr ? juce::roundToInt(
                parameter->convertFrom0to1(parameter->getValue())) : 0;
        }

        bool enabledForSlot(int slot) const
        {
            auto* parameter = enabled[static_cast<size_t>(slot)];
            return parameter != nullptr
                && parameter->convertFrom0to1(parameter->getValue()) >= 0.5f;
        }

        juce::RangedAudioParameter* dialParameter(int slot, bool phaseDial) const
        {
            return phaseDial ? phases[static_cast<size_t>(slot)] : depths[static_cast<size_t>(slot)];
        }

        float dialValue(int slot, bool phaseDial) const
        {
            auto* parameter = dialParameter(slot, phaseDial);
            return parameter != nullptr
                ? juce::jlimit(0.0f, 1.0f, parameter->convertFrom0to1(parameter->getValue()))
                : (phaseDial ? 0.0f : 1.0f);
        }

        juce::Rectangle<int> dialBounds(int visibleRow, bool phaseDial) const
        {
            return { phaseDial ? 38 : 18, 21 + visibleRow * rowHeight, 16, 16 };
        }

        int dialAt(int visibleRow, juce::Point<int> pos) const
        {
            for (const bool phaseDial : { false, true })
            {
                if (isEnv() && phaseDial) continue;
                const auto delta = pos.toFloat() - dialBounds(visibleRow, phaseDial).toFloat().getCentre();
                if (delta.x * delta.x + delta.y * delta.y <= 64.0f)
                    return phaseDial ? 1 : 0;
            }
            return -1;
        }

        void setDialTooltip(float value, bool phaseDial)
        {
            const auto name = phaseDial ? "Target Phase" : "Target Depth";
            const auto tooltip = phaseDial
                ? "Shift this target's position in the sequence ("
                    + juce::String(juce::roundToInt(value * 360.0f)) + juce::String::fromUTF8("\xc2\xb0") + ")"
                : "Modulation amount (" + juce::String(juce::roundToInt(isEnv()?value*200.0f-100.0f:value*100.0f)) + "%)";
            setName(name);
            setTooltip(tooltip);
            if (showHelp != nullptr)
                showHelp(parameterHelp(name, tooltip));
        }

        std::vector<int> assignedSlots() const
        {
            std::vector<int> result;
            for (int slot = 0; slot < vortex::sequencer::targetSlotCount;
                 ++slot)
                if (choiceForSlot(slot) > 0)
                    result.push_back(slot);
            return result;
        }

        int visibleRowCount() const
        {
            return juce::jmax(1, (getHeight() - 20) / rowHeight);
        }

        bool canScrollUp() const
        {
            return firstVisibleRow > 0;
        }

        bool canScrollDown() const
        {
            return firstVisibleRow + visibleRowCount()
                < static_cast<int>(assignedSlots().size());
        }

        juce::Rectangle<int> scrollUpBounds() const
        {
            return { getWidth() - 22, 1, 20, 18 };
        }

        juce::Rectangle<int> scrollDownBounds() const
        {
            return { getWidth() - 22, getHeight() - 14, 20, 13 };
        }

        VortexAudioProcessor& processor;
        const int bankIndex;
        std::function<void(const juce::String&)> showHelp;
        std::function<juce::Colour()> getThemeAccent;
        std::array<juce::RangedAudioParameter*,
                   vortex::sequencer::targetSlotCount> choices {};
        std::array<juce::RangedAudioParameter*,
                   vortex::sequencer::targetSlotCount> enabled {};
        std::array<juce::RangedAudioParameter*,
                   vortex::sequencer::targetSlotCount> depths {}, phases {};
        bool draggingPhase = false;
        juce::RangedAudioParameter* draggedDialParameter = nullptr;
        float dragStartDialValue = 1.0f;
        int dragStartY = 0;
        float dialDragSensitivity = 120.0f;
        bool dragOver = false;
        bool closingTargetList = false;
        std::unique_ptr<juce::AlertWindow> targetDialog;
        int firstVisibleRow = 0;
        static constexpr int rowHeight = 20;
    };

    class EnvelopeGraph final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit EnvelopeGraph(VortexAudioProcessor& p):processor(p)
        {
            setName("Envelope display");
            setTooltip("Detector input and smoothed envelope over the last 1.28 seconds (read only)");
            setMouseCursor(juce::MouseCursor::NormalCursor);
        }
        void refresh()
        {
            const auto next = processor.envelopeDisplay();
            const bool active = processor.isEnvelopeEffective();
            const bool missing = processor.isEnvelopeExternalSelected() && !processor.isEnvelopeExternalAvailable();
            if (next == history && active == displayedActive && missing == displayedMissing) return;
            history = next;
            displayedActive = active;
            displayedMissing = missing;
            repaint();
        }
        void paint(juce::Graphics& g) override
        {
            auto area=getLocalBounds().toFloat().reduced(1.0f);
            const auto& palette=processor.componentPalette();
            g.setColour(templateTheme::colour(palette,templateTheme::gridBackground));
            g.fillRoundedRectangle(area,4.0f);
            g.setColour(templateTheme::colour(palette,templateTheme::gridLine).withAlpha(0.55f));
            for(int i=1;i<4;++i) g.drawHorizontalLine(juce::roundToInt(area.getY()+area.getHeight()*i/4.0f),area.getX(),area.getRight());
            for(bool smooth:{false,true})
            {
                juce::Path path;
                for(size_t i=0;i<history.size();++i)
                {
                    const auto word=history[i];
                    const float v=static_cast<float>(smooth?(word&65535u):(word>>16))/65535.0f;
                    const float x=area.getX()+area.getWidth()*static_cast<float>(i)/static_cast<float>(history.size()-1);
                    const float y=area.getBottom()-1.0f-v*(area.getHeight()-2.0f);
                    if(i==0) path.startNewSubPath(x,y); else path.lineTo(x,y);
                }
                g.setColour(templateTheme::colour(palette,smooth?templateTheme::envelopeTrace:templateTheme::envelopeInput));
                g.strokePath(path,juce::PathStrokeType(smooth?1.5f:1.0f));
            }
            if (!displayedActive)
            {
                g.setFont(juce::FontOptions(10.5f));
                g.setColour(templateTheme::colour(palette,templateTheme::text));
                g.drawText(displayedMissing?"NO SIDECHAIN INPUT":"ENV OFF",
                    getLocalBounds(),juce::Justification::centred);
            }
        }
    private:
        VortexAudioProcessor& processor;
        std::array<std::uint32_t, templatefx::envelope::historySize> history {};
        bool displayedActive = false, displayedMissing = false;
    };

    SequencerPanel(VortexAudioProcessor& audioProcessor,
                   LookAndFeel& sharedLookAndFeel,
                   std::function<void(juce::Graphics&, juce::Rectangle<float>)> surroundPainter,
                   std::function<void(const juce::String&)> helpCallback,
                   std::function<juce::Colour()> themeAccentProvider, int bank)
        : processor(audioProcessor), bankIndex(bank),
          paintSurround(std::move(surroundPainter)),
          showHelp(std::move(helpCallback)),
          grid(audioProcessor, sharedLookAndFeel, patternMenuLookAndFeel, showHelp, bankIndex),
          targets(audioProcessor, showHelp, themeAccentProvider, bankIndex),
          envTargets(audioProcessor, showHelp, std::move(themeAccentProvider), vortex::sequencer::envBank),
          envGraph(audioProcessor)
    {
        setLookAndFeel(&sharedLookAndFeel);
        patternMenuLookAndFeel.setThemePalette(sharedLookAndFeel.getThemePalette());
        addMouseListener(this, true);
        addAndMakeVisible(grid);
        addAndMakeVisible(targets);
        addChildComponent(envTargets);
        addChildComponent(envGraph);
        // ENV view selection is independent of the shared ENV power parameter.
        dca::compactRadio::configure(envViewButton);
        envViewButton.getProperties().set("sequencerBankSelector", true);
        envViewButton.setButtonText("ENV");
        envViewButton.setName("Envelope");
        envViewButton.setTooltip("Show the envelope follower; sequencers and Gate continue running");
        envViewButton.setClickingTogglesState(false);
        envViewButton.onClick=[this] { if(onEnvViewChanged) onEnvViewChanged(!envView); };
        addAndMakeVisible(envViewButton);
        envPowerButton.setName("Envelope Power");
        envPowerButton.setTooltip("Enable the signal-driven envelope follower");
        envPowerButton.setClickingTogglesState(true);
        envPowerButton.getProperties().set("statusLedOnly",true);
        envPowerButton.getProperties().set("ledDiameter",8.0f);
        envPowerButton.getProperties().set("sequencerBankPower",true);
        envPowerButton.getProperties().set("activeColour",powerLedColour.toString());
        envPowerButton.getProperties().set("midiLearnId","envEnabled");
        envPowerButton.getProperties().set("envDragId","envEnabled");
        addAndMakeVisible(envPowerButton);
        envPowerAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters,"envEnabled",envPowerButton);
        envSource.setName("Envelope Source");
        envSource.setTooltip("Detect the main input (INT) or external sidechain (EXT)");
        envSource.setClickingTogglesState(true);
        envSource.setButtonText("INT");
        envSource.getProperties().set("standardTextButton",true);
        envSource.getProperties().set("yellowActive",true);
        envSource.getProperties().set("midiLearnId","envExternal");
        envSource.getProperties().set("envDragId","envExternal");
        addChildComponent(envSource);
        envSourceAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters,"envExternal",envSource);
        const std::array<const char*,6> envCaption {"SENS","ATT","REL","HP","LP","DEPTH"};
        const std::array<const char*,6> envNames {"Envelope Sensitivity","Envelope Attack","Envelope Release","Envelope Detection High-Pass","Envelope Detection Low-Pass","Envelope Depth"};
        const std::array<const char*,6> envHelp {"Adjust the detector input level",
            "Time for the envelope to rise","Time for the envelope to fall",
            "Remove low frequency detector content; 20 Hz bypasses",
            "Remove high frequency detector content; 20 kHz bypasses",
            "Bipolar overall modulation strength"};
        for(size_t i=0;i<envKnobs.size();++i)
        {
            const juce::String id=envIds[i];
            auto& k=envKnobs[i]; auto& label=envLabels[i];
            auto* param=processor.parameters.getParameter(id);
            const auto range=param->getNormalisableRange();
            configureKnob(k,range.start,range.end,range.interval);
            k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,59,18);
            k.setName(envNames[i]); k.setTooltip(envHelp[i]);
            label.setName(envNames[i]); label.setText(envCaption[i],juce::dontSendNotification);
            label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::Font(juce::FontOptions(10.5f,juce::Font::bold)));
            label.fixedCaptionWidth=true;
            label.parameterIdProvider=[id]{return id;};
            label.setTooltip(envHelp[i]);
            addChildComponent(k); addChildComponent(label);
            envAttachments[i]=makeSliderAttachment(id,k);
            if (i==3 || i==4)
            {
                k.textFromValueFunction=[](double v) { return v>=1000 ? juce::String(v/1000.0, v>=10000?1:2)+" kHz" : juce::String(v,0)+" Hz"; };
                k.valueFromTextFunction=[](const juce::String& text) { return static_cast<double>(text.getFloatValue())*(text.containsIgnoreCase("kHz")?1000.0:1.0); };
                k.updateText();
            }
            configureSavedReset(k,id);
        }
        setEnvView(false);
        for (int choice = 0; choice < 3; ++choice)
        {
            auto& button = bankButtons[static_cast<size_t>(choice)];
            dca::compactRadio::configure(button);
            button.getProperties().set("sequencerBankSelector", true);
            button.setButtonText("SEQ " + juce::String(choice + 1));
            button.setName("Sequencer " + juce::String(choice + 1));
            button.setTooltip("Select the sequencer to edit; enabled sequencers run together");
            button.setClickingTogglesState(false);
            button.setToggleState(choice == bankIndex, juce::dontSendNotification);
            button.onClick = [this, choice] { if (onBankSelected != nullptr) onBankSelected(choice); };
            addAndMakeVisible(button);

            auto& power = bankPowerButtons[static_cast<size_t>(choice)];
            power.setButtonText({});
            power.setName("Sequencer " + juce::String(choice + 1) + " Power");
            power.setTooltip("Enable or disable modulation for sequencer " + juce::String(choice + 1));
            power.setClickingTogglesState(true);
            power.getProperties().set("statusLedOnly", true);
            power.getProperties().set("sequencerBankPower", true);
            power.getProperties().set("activeColour", powerLedColour.toString());
            power.getProperties().set("midiLearnId", vortex::sequencer::bankId("sequencerEnabled", choice));
            addAndMakeVisible(power);
        }
        const std::array<juce::Component*, 37> components
        {{ &hostSync, &bipolarButton,
           &animateButton, &gateModeButtons[0], &gateModeButtons[1],
           &gateModeButtons[2], &gateModeButtons[3],
           &waveformBox, &userSequenceBox, &directionBox, &directionModeBox,
           &rateSlider, &startSlider, &endSlider, &attackSlider,
           &releaseSlider, &peakSlider, &moveSlider,
           &startLabel, &endLabel, &attackLabel, &releaseLabel,
           &peakLabel, &moveLabel, &shortGateLabel, &longGateLabel,
           &nudgeLeft, &nudgeRight, &gateNudgeLeft, &gateNudgeRight,
           &rangeLinkButton,
           &shortGateSlider, &longGateSlider, &gateAttackSlider, &gateReleaseSlider,
           &gateAttackLabel, &gateReleaseLabel }};
        for (auto* component : components)
            addAndMakeVisible(component);

        waveformBox.getProperties().set("midiLearnId", vortex::sequencer::bankId("sequencerWaveform", bankIndex));
        userSequenceBox.getProperties().set("midiLearnId", vortex::sequencer::bankId("sequencerUserSequence", bankIndex));
        directionBox.getProperties().set("midiLearnId", vortex::sequencer::bankId("sequencerDirection", bankIndex));
        directionModeBox.getProperties().set("midiLearnId", vortex::sequencer::bankId("sequencerDirectionMode", bankIndex));
        hostSync.getProperties().set("midiLearnId", vortex::sequencer::bankId("sequencerHostSync", bankIndex));
        rangeLinkButton.getProperties().set("midiLearnId", vortex::sequencer::bankId("sequencerRangeLink", bankIndex));
        hostSync.setButtonText("HOST SYNC");
        bipolarButton.setButtonText("UNIPOLAR +");
        animateButton.setButtonText("ANIMATE");
        hostSync.setName("Host Sync");
        bipolarButton.setName("Sequencer Polarity");
        animateButton.setName("Animate");
        waveformBox.setName("Waveform");
        userSequenceBox.setName("User Sequence");
        directionBox.setName("Direction");
        directionModeBox.setName("Direction Mode");
        directionModeBox.setTooltip("Direction Mode: Normal runs continuously; Played runs from the start while MIDI notes are held; Step advances once per MIDI phrase or chord. Env Played runs while the envelope is active; Env Step advances once per envelope trigger (50% on, 45% rearm).");
        rateSlider.setName("Rate");
        startSlider.setName("Start");
        endSlider.setName("End");
        rangeLinkButton.setName("Start / End Link");
        attackSlider.setName("SQ ATT");
        releaseSlider.setName("SQ REL");
        peakSlider.setName("Depth");
        moveSlider.setName("Offset");
        shortGateSlider.setName("Short");
        longGateSlider.setName("Long");
        gateAttackSlider.setName("GT ATT");
        gateReleaseSlider.setName("GT REL");
        grid.setName("Steps");
        targets.setName("Targets");
        for (auto* button : { &hostSync, &bipolarButton,
                              &animateButton })
        {
            button->setClickingTogglesState(true);
            button->setColour(juce::ToggleButton::textColourId,
                              knobLabelColour);
            button->getProperties().set("activeColour",
                                        controlAccentColour.toString());
            button->getProperties().set("sequencerLabelStyle", true);
        }
        hostSync.getProperties().set("activeColour",
                                     juce::Colour(0xffffad42).toString());
        bipolarButton.setClickingTogglesState(false);
        bipolarButton.setToggleState(true, juce::dontSendNotification);
        for (auto* button : { &hostSync, &animateButton, &bipolarButton })
            button->getProperties().set("smallSequencerLed", true);
        const std::array<juce::String, 4> gateModeNames { "INPUT", "EFFECT", "OUTPUT", "OFF" };
        for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
        {
            auto& button = gateModeButtons[i];
            button.setButtonText(gateModeNames[i]);
            button.setName("Gate Mode: " + gateModeNames[i]);
            dca::compactRadio::configure(button);
            button.setClickingTogglesState(false);
            button.getProperties().set("midiLearnId", "sequencerGateMode");
        }
        nudgeLeft.getProperties().set("midiLearnId", vortex::sequencer::bankId("sequencerStepNudge", bankIndex));
        nudgeRight.getProperties().set("midiLearnId", vortex::sequencer::bankId("sequencerStepNudge", bankIndex));
        gateNudgeLeft.getProperties().set("midiLearnId", "sequencerGateNudge");
        gateNudgeRight.getProperties().set("midiLearnId", "sequencerGateNudge");
        nudgeLeft.setName("Nudge pattern left");
        nudgeRight.setName("Nudge pattern right");
        gateNudgeLeft.setName("Nudge Gates left");
        gateNudgeRight.setName("Nudge Gates right");
        for (auto* button : { &nudgeLeft, &nudgeRight,
                              &gateNudgeLeft, &gateNudgeRight })
            button->setClickingTogglesState(false);
        nudgeLeft.getProperties().set("presetArrowDirection", -1);
        nudgeRight.getProperties().set("presetArrowDirection", 1);
        gateNudgeLeft.getProperties().set("presetArrowDirection", -1);
        gateNudgeRight.getProperties().set("presetArrowDirection", 1);
        for (auto* button : { &nudgeLeft, &nudgeRight,
                              &gateNudgeLeft, &gateNudgeRight })
            button->getProperties().set("compactPresetArrow", true);
        rangeLinkButton.setButtonText({});
        rangeLinkButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        rangeLinkButton.setClickingTogglesState(true);
        rangeLinkButton.getProperties().set("rangeLinkIcon", true);
        rangeLinkButton.getProperties().set("yellowActive", true);
        rangeLinkButton.getProperties().set("compactRangeLink", true);
        rangeLinkButton.getProperties().set("activeColour",
                                             controlAccentColour.toString());
        nudgeLeft.onClick = [this] { grid.nudge(-1); };
        nudgeRight.onClick = [this] { grid.nudge(1); };
        gateNudgeLeft.onClick = [this] { grid.nudgeGates(-1); };
        gateNudgeRight.onClick = [this] { grid.nudgeGates(1); };

        hostSync.setTooltip("Synchronise the sequencer clock to the host tempo");
        bipolarButton.setTooltip(
            "Cycle target movement between Unipolar +, Bipolar and Unipolar -");
        animateButton.setTooltip(
            "Animate assigned controls without changing their stored values");
        animateButton.onClick = [this]
        {
            updateAnimatedControls();
            if (onAnimateChanged != nullptr)
                onAnimateChanged();
        };
        waveformBox.setTooltip("Replace the steps with a generated waveform");
        userSequenceBox.setTooltip("Load a saved user sequence");
        rateSlider.setTooltip("Set the sequencer rate");
        startSlider.setTooltip("Set the first step in the playback range");
        rangeLinkButton.setTooltip("Link Start and End so the range moves without changing length");
        endSlider.setTooltip("Set the last step in the playback range");
        directionBox.setTooltip("Direction: Choose how the sequence traverses its selected range (Forward, Reverse, Bounce, Random or Once). Once plays one pass; Step + Once holds the last step.");
        attackSlider.setTooltip("Smooth the rising edge between sequence steps");
        releaseSlider.setTooltip("Smooth the falling edge between sequence steps");
        peakSlider.setTooltip("Move all steps toward neutral or full scale; 0% restores the original curve");
        moveSlider.setTooltip("Offset the complete sequence up or down");
        nudgeLeft.setTooltip("Move the step values one position left");
        nudgeRight.setTooltip("Move the step values one position right");
        gateNudgeLeft.setTooltip("Move the Gate states one position left");
        gateNudgeRight.setTooltip("Move the Gate states one position right");
        shortGateSlider.setTooltip(
            "Set how much of a step remains open in Short Gate mode");
        longGateSlider.setTooltip(
            "Set how much of a step remains open in Long Gate mode");
        gateAttackSlider.setTooltip("Smooth the opening edge of each Gate pulse; 0 ms opens instantly");
        gateReleaseSlider.setTooltip("Smooth the closing edge of each Gate pulse; 0 ms closes instantly");
        gateModeButtons[0].setTooltip("Gate the input signal before the effect");
        gateModeButtons[1].setTooltip("Gate the effect signal only");
        gateModeButtons[2].setTooltip("Gate the complete output signal");
        gateModeButtons[3].setTooltip("Bypass Gate processing");

        // These headings are painted, so give them invisible help hit areas
        // with the same descriptions as their corresponding controls.
        const std::array<juce::Component*, 1> headingControls
        {{ &rateSlider }};
        for (size_t i = 0; i < headingControls.size(); ++i)
        {
            auto& heading = headingHelpAreas[i];
            auto* control = headingControls[i];
            heading.setName(control->getName());
            if (auto* tooltip = dynamic_cast<juce::TooltipClient*>(control))
                heading.setTooltip(tooltip->getTooltip());
            heading.setInterceptsMouseClicks(true, false);
            addAndMakeVisible(heading);
        }

        const auto configureTargetLabel = [](ParameterDragLabel& label,
                                             const juce::String& text,
                                             const juce::String& parameterId)
        {
            label.setText(text, juce::dontSendNotification);
            label.setName(text);
            label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::Font(juce::FontOptions(
                10.5f, juce::Font::bold)));
            label.setColour(juce::Label::textColourId, knobLabelColour);
            label.setInterceptsMouseClicks(true, false);
            label.parameterIdProvider = [parameterId] { return parameterId; };
            label.setTooltip("Drag " + text
                             + " onto a sequencer target slot");
        };
        configureTargetLabel(startLabel, "START", vortex::sequencer::bankId("sequencerStart", bankIndex));
        configureTargetLabel(endLabel, "END", vortex::sequencer::bankId("sequencerEnd", bankIndex));
        configureTargetLabel(attackLabel, "SQ ATT", vortex::sequencer::bankId("sequencerAttack", bankIndex));
        configureTargetLabel(releaseLabel, "SQ REL", vortex::sequencer::bankId("sequencerRelease", bankIndex));
        configureTargetLabel(peakLabel, "DEPTH", vortex::sequencer::bankId("sequencerPeak", bankIndex));
        configureTargetLabel(moveLabel, "OFFSET", vortex::sequencer::bankId("sequencerMove", bankIndex));
        configureTargetLabel(shortGateLabel, "SHORT",
                             "sequencerGateShortLength");
        configureTargetLabel(longGateLabel, "LONG",
                             "sequencerGateLongLength");
        configureTargetLabel(gateAttackLabel, "GT ATT", "sequencerGateAttack");
        configureTargetLabel(gateReleaseLabel, "GT REL", "sequencerGateRelease");
        gateAttackLabel.setTooltip(gateAttackSlider.getTooltip());
        gateReleaseLabel.setTooltip(gateReleaseSlider.getTooltip());
        startLabel.setTooltip(startSlider.getTooltip());
        endLabel.setTooltip(endSlider.getTooltip());
        attackLabel.setTooltip(attackSlider.getTooltip());
        releaseLabel.setTooltip(releaseSlider.getTooltip());
        peakLabel.setTooltip(peakSlider.getTooltip());
        moveLabel.setTooltip(moveSlider.getTooltip());
        shortGateLabel.setTooltip(shortGateSlider.getTooltip());
        longGateLabel.setTooltip(longGateSlider.getTooltip());

        waveformBox.addItem("Saw", 1);
        waveformBox.addItem("Saw Double", 2);
        waveformBox.addItem("Saw Down", 3);
        waveformBox.addItem("Saw Down Double", 4);
        waveformBox.addItem("Sine", 5);
        waveformBox.addItem("Sine Double", 6);
        waveformBox.addItem("Triangle", 7);
        waveformBox.addItem("Triangle Double", 8);
        waveformBox.addItem("Pulse 25", 9);
        waveformBox.addItem("Pulse 25 Double", 10);
        waveformBox.addItem("Square", 11);
        waveformBox.addItem("Square Double", 12);
        waveformBox.addItem("Pulse 75", 13);
        waveformBox.addItem("Pulse 75 Double", 14);
        waveformBox.setTextWhenNothingSelected("WAVEFORM");
        waveformBox.onChange = [this]
        {
            processor.selectWaveform(waveformBox.getSelectedItemIndex(), true, bankIndex);
            displayedWaveform = processor.getSelectedWaveform(bankIndex);
            grid.repaint();
        };
        displayedWaveform = processor.getSelectedWaveform(bankIndex);
        waveformBox.setSelectedItemIndex(displayedWaveform, juce::dontSendNotification);

        directionBox.addItem("Bounce", 2);
        directionBox.addItem("Forward", 1);
        directionBox.addItem("Once", 6);
        directionModeBox.addItem("Env Played", 2);
        directionModeBox.addItem("Env Step", 3);
        directionModeBox.addItem("Normal", 1);
        directionModeBox.addItem("Played", 4);
        directionModeBox.addItem("Step", 5);
        directionBox.addItem("Random", 5);
        directionBox.addItem("Reverse", 3);
        const std::array<juce::ComboBox*, 4> sequenceBoxes { &waveformBox, &userSequenceBox, &directionBox, &directionModeBox };
        for (auto* box : sequenceBoxes)
        {
            box->setJustificationType(juce::Justification::centred);
            box->setColour(juce::ComboBox::backgroundColourId,
                           juce::Colour(0xff19151f));
            box->setColour(juce::ComboBox::textColourId, knobValueColour);
            box->setColour(juce::ComboBox::outlineColourId, knobTrackColour);
            box->setColour(juce::ComboBox::arrowColourId,
                           knobIndicatorColour);
            box->setScrollWheelEnabled(true);
            box->getProperties().set("compactClosedCombo", true);
        }
        directionAttachment = std::make_unique<dca::SortedChoiceAttachment>(
            *processor.parameters.getParameter(vortex::sequencer::bankId("sequencerDirection", bankIndex)), directionBox, 4, 1);
        directionModeAttachment = std::make_unique<dca::SortedChoiceAttachment>(
            *processor.parameters.getParameter(vortex::sequencer::bankId("sequencerDirectionMode", bankIndex)), directionModeBox);
        hostSyncAttachment = std::make_unique<
            juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.parameters, vortex::sequencer::bankId("sequencerHostSync", bankIndex), hostSync);
        for (int choice = 0; choice < 3; ++choice)
        {
            const auto index = static_cast<size_t>(choice);
            bankPowerAttachments[index] = std::make_unique<
                juce::AudioProcessorValueTreeState::ButtonAttachment>(
                    processor.parameters, vortex::sequencer::bankId("sequencerEnabled", choice), bankPowerButtons[index]);
        }
        bankPowerButtons[static_cast<size_t>(bankIndex)].onStateChange = [this]
        {
            updateSequencerControlEnablement();
        };
        updateSequencerControlEnablement();
        auto* bipolarParameter = processor.parameters.getParameter(
            vortex::sequencer::bankId("sequencerBipolar", bankIndex));
        auto* negativeParameter = processor.parameters.getParameter(
            vortex::sequencer::bankId("sequencerUnipolarNegative", bankIndex));
        jassert(bipolarParameter != nullptr && negativeParameter != nullptr);
        if (bipolarParameter != nullptr && negativeParameter != nullptr)
        {
            bipolarModeAttachment = std::make_unique<juce::ParameterAttachment>(
                *bipolarParameter,
                [this](float)
                {
                    if (! updatingPolarityParameters)
                        syncPolarityFromParameters();
                }, nullptr);
            negativeModeAttachment = std::make_unique<juce::ParameterAttachment>(
                *negativeParameter,
                [this](float)
                {
                    if (! updatingPolarityParameters)
                        syncPolarityFromParameters();
                }, nullptr);
            bipolarButton.onClick = [this] { cyclePolarityMode(); };
            bipolarModeAttachment->sendInitialUpdate();
            negativeModeAttachment->sendInitialUpdate();
            syncPolarityFromParameters();
        }
        rangeLinkAttachment = std::make_unique<
            juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.parameters, vortex::sequencer::bankId("sequencerRangeLink", bankIndex), rangeLinkButton);
        if (auto* gateModeParameter = processor.parameters.getParameter(
                "sequencerGateMode"))
        {
            gateModeAttachment = std::make_unique<juce::ParameterAttachment>(
                *gateModeParameter,
                [this](float)
                {
                    if (! updatingGateModeParameter)
                        syncGateModeFromParameter();
                }, nullptr);
            for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
                gateModeButtons[i].onClick = [this, i] { selectGateMode(static_cast<int>(i)); };
            gateModeAttachment->sendInitialUpdate();
            syncGateModeFromParameter();
        }

        configureKnob(rateSlider, 0.0, 13.0, 1.0);
        configureKnob(startSlider, 1.0, 31.0, 1.0);
        configureKnob(endSlider, 2.0, 32.0, 1.0);
        configureKnob(attackSlider, 0.0, 1.0, 0.0);
        configureKnob(releaseSlider, 0.0, 1.0, 0.0);
        attackSlider.textFromValueFunction
            = releaseSlider.textFromValueFunction
            = [](double value)
            {
                return juce::String(juce::roundToInt(value * 100.0)) + "%";
            };
        attackSlider.valueFromTextFunction
            = releaseSlider.valueFromTextFunction
            = [](const juce::String& text)
            {
                const double entered = text.getDoubleValue();
                return juce::jlimit(0.0, 1.0,
                                    entered > 1.0 || text.containsChar('%')
                                        ? entered * 0.01 : entered);
            };
        attackSlider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 52, 14);
        releaseSlider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 52, 14);
        configureKnob(shortGateSlider, 0.10, 0.60, 0.0);
        configureKnob(longGateSlider, 0.65, 0.95, 0.0);
        shortGateSlider.setDoubleClickReturnValue(true, 0.50);
        longGateSlider.setDoubleClickReturnValue(true, 0.90);
        for (auto* slider : { &gateAttackSlider, &gateReleaseSlider })
        {
            configureKnob(*slider, 0.0, 100.0, 0.0);
            slider->setDoubleClickReturnValue(true, 2.0);
            slider->textFromValueFunction = [](double value)
            {
                return juce::String(value, std::abs(value - std::round(value)) < 0.0001 ? 0 : 1) + "ms";
            };
            slider->valueFromTextFunction = [](const juce::String& text) { return text.getDoubleValue(); };
        }
        configureKnob(peakSlider, -1.0, 1.0, 0.0);
        configureKnob(moveSlider, -1.0, 1.0, 0.0);
        peakSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 14);
        moveSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 14);
        peakSlider.setScrollWheelEnabled(true);
        moveSlider.setScrollWheelEnabled(true);
        peakSlider.setDoubleClickReturnValue(true, 0.0);
        rateAttachment = makeSliderAttachment(vortex::sequencer::bankId("sequencerRate", bankIndex), rateSlider);
        startAttachment = makeSliderAttachment(vortex::sequencer::bankId("sequencerStart", bankIndex), startSlider);
        endAttachment = makeSliderAttachment(vortex::sequencer::bankId("sequencerEnd", bankIndex), endSlider);
        attackAttachment = makeSliderAttachment(vortex::sequencer::bankId("sequencerAttack", bankIndex), attackSlider);
        releaseAttachment = makeSliderAttachment(vortex::sequencer::bankId("sequencerRelease", bankIndex), releaseSlider);
        peakAttachment = makeSliderAttachment(vortex::sequencer::bankId("sequencerPeak", bankIndex), peakSlider);
        moveAttachment = makeSliderAttachment(vortex::sequencer::bankId("sequencerMove", bankIndex), moveSlider);
        shortGateAttachment = makeSliderAttachment(
            "sequencerGateShortLength", shortGateSlider);
        longGateAttachment = makeSliderAttachment(
            "sequencerGateLongLength", longGateSlider);
        configureSavedReset(rateSlider, vortex::sequencer::bankId("sequencerRate", bankIndex));
        configureSavedReset(startSlider, vortex::sequencer::bankId("sequencerStart", bankIndex));
        configureSavedReset(endSlider, vortex::sequencer::bankId("sequencerEnd", bankIndex));
        configureSavedReset(attackSlider, vortex::sequencer::bankId("sequencerAttack", bankIndex));
        configureSavedReset(releaseSlider, vortex::sequencer::bankId("sequencerRelease", bankIndex));
        configureSavedReset(peakSlider, vortex::sequencer::bankId("sequencerPeak", bankIndex));
        configureSavedReset(moveSlider, vortex::sequencer::bankId("sequencerMove", bankIndex));
        configureSavedReset(shortGateSlider, "sequencerGateShortLength");
        configureSavedReset(longGateSlider, "sequencerGateLongLength");
        gateAttackAttachment = makeSliderAttachment("sequencerGateAttack", gateAttackSlider);
        gateReleaseAttachment = makeSliderAttachment("sequencerGateRelease", gateReleaseSlider);
        configureSavedReset(gateAttackSlider, "sequencerGateAttack");
        configureSavedReset(gateReleaseSlider, "sequencerGateRelease");
        gateAttackSlider.updateText();
        gateReleaseSlider.updateText();
        linkedRangeLength = juce::jmax(
            1, juce::roundToInt(endSlider.getValue()
                               - startSlider.getValue()));
        rangeLinkButton.onClick = [this]
        {
            if (rangeLinkButton.getToggleState())
                linkedRangeLength = juce::jmax(
                    1, juce::roundToInt(endSlider.getValue()
                                       - startSlider.getValue()));
        };
        startSlider.onValueChange = [this]
        {
            if (! rangeLinkButton.getToggleState() || updatingLinkedRange)
                return;
            const juce::ScopedValueSetter<bool> guard(updatingLinkedRange, true);
            const int startValue = juce::roundToInt(startSlider.getValue());
            const int requestedEnd = startValue + linkedRangeLength;
            if (requestedEnd <= vortex::sequencer::stepCount)
                endSlider.setValue(requestedEnd, juce::sendNotificationSync);
            else
                startSlider.setValue(vortex::sequencer::stepCount
                                         - linkedRangeLength,
                                     juce::sendNotificationSync);
        };
        endSlider.onValueChange = [this]
        {
            if (! rangeLinkButton.getToggleState() || updatingLinkedRange)
                return;
            const juce::ScopedValueSetter<bool> guard(updatingLinkedRange, true);
            const int endValue = juce::roundToInt(endSlider.getValue());
            const int requestedStart = endValue - linkedRangeLength;
            if (requestedStart >= 1)
                startSlider.setValue(requestedStart, juce::sendNotificationSync);
            else
                endSlider.setValue(1 + linkedRangeLength,
                                   juce::sendNotificationSync);
        };
        rateSlider.textFromValueFunction = [](double value)
        {
            static const std::array<const char*, 14> names
            { "1/128", "1/64T", "1/64", "1/32T", "1/32", "1/16T",
              "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2T", "1/2", "1/1" };
            return juce::String(names[static_cast<size_t>(juce::jlimit(
                0, 13, juce::roundToInt(value)))]);
        };
        peakSlider.textFromValueFunction = moveSlider.textFromValueFunction
            = [](double value)
            {
                const auto percent = value * 100.0;
                return std::abs(percent) < 0.05
                    ? juce::String("0%")
                    : juce::String(percent, 1) + "%";
            };
        peakSlider.valueFromTextFunction = moveSlider.valueFromTextFunction
            = [](const juce::String& text) { return juce::jlimit(-1.0, 1.0, 0.01 * static_cast<double>(text.getFloatValue())); };
        shortGateSlider.textFromValueFunction
            = longGateSlider.textFromValueFunction
            = [](double value) { return juce::String(value * 100.0, 0) + "%"; };
        attackSlider.updateText();
        releaseSlider.updateText();
        peakSlider.updateText();
        moveSlider.updateText();

        grid.onSaveRequested = [this] { saveUserSequence(); };
        userSequenceBox.setTextWhenNothingSelected("USER");
        userSequenceBox.onChange = [this] { loadSelectedUserSequence(); };
        refreshUserSequences();
        updateAccent();
    }

    ~SequencerPanel() override
    {
        sequenceFileChooser.reset();
        removeMouseListener(this);
        setLookAndFeel(nullptr);
    }

    juce::Colour getAccent() const noexcept { return accent; }
    bool getAnimate() const noexcept
    {
        return animateButton.getToggleState();
    }
    void setAnimate(bool shouldAnimate)
    {
        animateButton.setToggleState(shouldAnimate,
                                     juce::dontSendNotification);
        updateAnimatedControls();
    }
    std::function<void()> onAnimateChanged;
    std::function<void(int)> onBankSelected;
    std::function<void(bool)> onEnvViewChanged;
    void setEnvView(bool enabled)
    {
        envView=enabled;
        envViewButton.setToggleState(enabled,juce::dontSendNotification);
        grid.setVisible(!enabled);
        targets.setEnabled(enabled || sequencerControlsEnabled);
        envTargets.setVisible(enabled); envGraph.setVisible(enabled); envSource.setVisible(enabled);
        for(auto& k:envKnobs) k.setVisible(enabled);
        for(auto& label:envLabels) label.setVisible(enabled);
        if (enabled) envGraph.refresh();
        repaint();
    }
    bool isSequenceChooserActive() const noexcept { return sequenceChooserActive; }

    void refreshComponentTheme(const templateTheme::Palette& palette)
    {
        patternMenuLookAndFeel.setThemePalette(palette);
        updateAccent();
        grid.repaint(); targets.repaint(); envGraph.repaint(); envTargets.repaint(); repaint();
    }

    void updateTargetHighlights()
    {
        const auto update = [this](ParameterDragLabel& label)
        {
            const auto parameterId = label.parameterIdProvider != nullptr
                ? label.parameterIdProvider() : juce::String();
            const int assignedBank = processor.assignedSequencerBank(vortex::sequencer::targetChoiceForParameter(parameterId));
            label.setTargetAppearance(assignedBank >= 0, assignedBank >= 0 ? processor.sequencerColour(assignedBank) : accent);
        };
        update(startLabel);
        update(endLabel);
        update(attackLabel);
        update(releaseLabel);
        update(peakLabel);
        update(moveLabel);
        update(shortGateLabel);
        update(longGateLabel);
        update(gateAttackLabel);
        update(gateReleaseLabel);
        for(auto& label:envLabels) update(label);
    }
    void timerTick()
    {
        if (displayedWaveform != processor.getSelectedWaveform(bankIndex))
        {
            displayedWaveform = processor.getSelectedWaveform(bankIndex);
            waveformBox.setSelectedItemIndex(displayedWaveform, juce::dontSendNotification);
        }
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastUserRefresh >= 500u && !userSequenceBox.isPopupActive())
        {
            lastUserRefresh = now;
            refreshUserSequences();
        }
        if (displayedUserSequence != processor.getSelectedUserSequence(bankIndex))
        {
            displayedUserSequence = processor.getSelectedUserSequence(bankIndex);
            userSequenceBox.setSelectedItemIndex(userSequenceFiles.indexOf(displayedUserSequence), juce::dontSendNotification);
        }
        updateSequencerControlEnablement();
        if (! updatingPolarityParameters)
            syncPolarityFromParameters();
        if (! updatingGateModeParameter)
            syncGateModeFromParameter();
        if (!envView) grid.repaint();
        targets.repaint();
        if (envView) { envTargets.repaint(); envGraph.refresh(); }
        const auto source=processor.getSequencerAnimatedNormalised("envExternal");
        envSource.setButtonText((getAnimate() && source.has_value()?*source>=0.5f:envSource.getToggleState())?"EXT":"INT");
        if(getAnimate() && source.has_value()) envSource.getProperties().set("animatedToggleState",*source>=0.5f);
        else envSource.getProperties().remove("animatedToggleState");
        envSource.repaint();
        auto& props=envPowerButton.getProperties();
        const auto power=processor.getSequencerAnimatedNormalised("envEnabled");
        if(getAnimate() && power.has_value()) props.set("animatedToggleState",*power>=0.5f);
        else props.remove("animatedToggleState");
        envPowerButton.repaint();
        updateAnimatedControls();
    }

    void paint(juce::Graphics& graphics) override
    {
        if (paintSurround != nullptr)
            paintSurround(graphics, getLocalBounds().toFloat());
        const auto panelColour = templateTheme::colour(
            templateTheme::getPalette(getLookAndFeel()), templateTheme::sequencerPanelBackground);
        const auto drawPanel = [this, &graphics, panelColour](juce::Rectangle<float> area)
        {
            graphics.setColour(panelColour);
            graphics.fillRoundedRectangle(area, 8.0f);
            graphics.setColour(templateTheme::ink(*this, knobTrackColour));
            graphics.drawRoundedRectangle(area, 8.0f, 1.0f);
        };
        drawPanel({ 10.0f, 10.0f, static_cast<float>(getWidth() - 20), 68.0f });
        drawPanel({ 10.0f, 84.0f, static_cast<float>(getWidth() - 20), 152.0f });
        if (envView) drawPanel({ 194.0f, 92.0f, 388.0f, 136.0f });
        graphics.setColour(timingControlsEnabled
            ? templateTheme::ink(*this, knobLabelColour) : sequencerDisabledText(*this));
        graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        graphics.drawText("RATE", 301, 11, 52, 13,
                          juce::Justification::centred);
        graphics.setColour(sequencerControlsEnabled
            ? templateTheme::ink(*this, knobLabelColour) : sequencerDisabledText(*this));
        graphics.drawText("STEPS", 12, 190, 58, 13,
                          juce::Justification::centred);
        graphics.setColour(gateControlsEnabled
            ? templateTheme::ink(*this, knobLabelColour) : sequencerDisabledText(*this));
        graphics.drawText("GATE", 70, 190, 62, 13,
                          juce::Justification::centred);
    }

    void resized() override
    {
        for (int choice = 0; choice < 3; ++choice)
        {
            const auto index = static_cast<size_t>(choice);
            bankPowerButtons[index].setBounds(16, 17 + choice * 20, 16, 16);
            bankButtons[index].setBounds(34, 15 + choice * 20, 64, 18);
        }
        envPowerButton.setBounds(100, 17, 16, 16);
        envViewButton.setBounds(118, 15, 80, 18);
        hostSync.setBounds(100, 35, 100, 18);
        animateButton.setBounds(100, 55, 100, 18);
        hostSync.getProperties().set("fixedLedCentreX",8.0f);
        animateButton.getProperties().set("fixedLedCentreX",8.0f);
        waveformBox.setBounds(205, 19, 90, 20);
        userSequenceBox.setBounds(205, 49, 90, 20);
        headingHelpAreas[0].setBounds(301, 11, 52, 13);
        rateSlider.setBounds(305, 26, 44, 48);
        startLabel.setBounds(353, 11, 52, 13);
        startSlider.setBounds(357, 26, 44, 48);
        rangeLinkButton.setBounds(402, 33, 18, 18);
        endLabel.setBounds(419, 11, 52, 13);
        endSlider.setBounds(423, 26, 44, 48);
        directionModeBox.setBounds(477, 19, 90, 20);
        directionBox.setBounds(477, 49, 90, 20);
        shortGateLabel.setBounds(656, 11, 56, 13);
        shortGateSlider.setBounds(662, 26, 44, 48);
        longGateLabel.setBounds(714, 11, 56, 13);
        longGateSlider.setBounds(720, 26, 44, 48);
        gateAttackLabel.setBounds(771, 11, 58, 13);
        gateAttackSlider.setBounds(774, 26, 52, 48);
        gateReleaseLabel.setBounds(829, 11, 58, 13);
        gateReleaseSlider.setBounds(832, 26, 52, 48);
        // Four headerless radio rows before the Gate knobs.
        // The shared 10 px ring and 9 px label stay intact; only row pitch is compacted.
        for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
            gateModeButtons[i].setBounds(586, 12 + static_cast<int>(i) * 16, 68, 16);
        bipolarButton.setBounds(12, 88, 118, 24);
        // Anchor every polarity caption to the centred UNIPOLAR + layout.
        // The LED and text origin must not move as the mode changes.
        const juce::Font polarityFont(juce::FontOptions(10.5f, juce::Font::bold));
        const float polarityCaptionWidth = juce::GlyphArrangement::getStringWidth(
            polarityFont, "UNIPOLAR +");
        const float polarityLedDiameter = dca::compactRadio::labelLedDiameter(bipolarButton);
        const float polarityContentX = static_cast<float>(bipolarButton.getWidth()) * 0.5f
            - (polarityLedDiameter + 5.0f + polarityCaptionWidth) * 0.5f;
        bipolarButton.getProperties().set("fixedLedCentreX",
            polarityContentX + polarityLedDiameter * 0.5f);
        attackLabel.setBounds(12, 118, 58, 13);
        releaseLabel.setBounds(70, 118, 62, 13);
        peakLabel.setBounds(135, 93, 58, 13);
        moveLabel.setBounds(135, 167, 58, 13);
        attackSlider.setBounds(15, 131, 52, 49);
        releaseSlider.setBounds(75, 131, 52, 49);
        peakSlider.setBounds(137, 107, 56, 40);
        moveSlider.setBounds(137, 181, 56, 40);
        nudgeLeft.setBounds(18, 204, 20, 20);
        nudgeRight.setBounds(44, 204, 20, 20);
        gateNudgeLeft.setBounds(78, 204, 20, 20);
        gateNudgeRight.setBounds(104, 204, 20, 20);
        grid.setBounds(194, 92, 554, 136);
        targets.setBounds(754, 92, getWidth() - 772, 136);
        envTargets.setBounds(590,92,158,136);
        envSource.setBounds(198,96,42,18);
        envGraph.setBounds(245,96,333,68);
        for(int i=0;i<static_cast<int>(envKnobs.size());++i)
        {
            int x=198+i*63;
            envLabels[static_cast<size_t>(i)].setBounds(x,164,63,13);
            envKnobs[static_cast<size_t>(i)].setBounds(x+2,177,59,48);
        }
    }

    void visitMidiTargetDials(const std::function<void(juce::Component&, const juce::String&, juce::Rectangle<int>, bool)>& visit)
    { if (targets.isShowing()) targets.visitMidiTargetDials(visit); if(envTargets.isShowing()) envTargets.visitMidiTargetDials(visit); }
private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    void setPolarityMode(int polarityMode)
    {
        polarityMode = juce::jlimit(0, 2, polarityMode);
        displayedPolarityMode = polarityMode;
        grid.setPolarityMode(polarityMode);

        const bool isBipolar = polarityMode == 1;
        const bool isNegative = polarityMode == 2;
        bipolarButton.setButtonText(isBipolar ? "BIPOLAR"
            : (isNegative ? "UNIPOLAR -" : "UNIPOLAR +"));
        bipolarButton.getProperties().set(
            "activeColour",
            (isBipolar ? bipolarLedColour
                       : (isNegative ? unipolarNegativeLedColour
                                     : controlAccentColour)).toString());
        bipolarButton.setToggleState(true, juce::dontSendNotification);
        bipolarButton.repaint();
    }

    void syncPolarityFromParameters()
    {
        const auto* bipolar = processor.parameters.getRawParameterValue(
            vortex::sequencer::bankId("sequencerBipolar", bankIndex));
        const auto* negative = processor.parameters.getRawParameterValue(
            vortex::sequencer::bankId("sequencerUnipolarNegative", bankIndex));
        const bool isBipolar = bipolar != nullptr && bipolar->load() >= 0.5f;
        const bool isNegative = ! isBipolar && negative != nullptr
            && negative->load() >= 0.5f;
        const int polarityMode = isBipolar ? 1 : (isNegative ? 2 : 0);
        if (displayedPolarityMode == polarityMode)
            return;
        setPolarityMode(polarityMode);
    }

    void cyclePolarityMode()
    {
        if (bipolarModeAttachment == nullptr
            || negativeModeAttachment == nullptr)
            return;

        const int nextMode = (juce::jlimit(0, 2, displayedPolarityMode) + 1) % 3;

        // Advance the label, LED and grid as one state. The two persisted
        // booleans are then written as a canonical pair without exposing the
        // intermediate pair through either attachment callback.
        setPolarityMode(nextMode);
        const juce::ScopedValueSetter<bool> guard(
            updatingPolarityParameters, true);
        negativeModeAttachment->setValueAsCompleteGesture(
            nextMode == 2 ? 1.0f : 0.0f);
        bipolarModeAttachment->setValueAsCompleteGesture(
            nextMode == 1 ? 1.0f : 0.0f);
    }

    void setGateMode(int gateMode)
    {
        gateMode = juce::jlimit(0, 3, gateMode);
        displayedGateMode = gateMode;
        for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
            gateModeButtons[i].setToggleState(static_cast<int>(i) == gateMode,
                                               juce::dontSendNotification);
        updateSequencerControlEnablement();
    }

    void syncGateModeFromParameter()
    {
        const auto* gateMode = processor.parameters.getRawParameterValue(
            "sequencerGateMode");
        const int mode = gateMode != nullptr
            ? juce::jlimit(0, 3, juce::roundToInt(gateMode->load())) : 0;
        if (displayedGateMode != mode)
            setGateMode(mode);
    }

    void selectGateMode(int nextMode)
    {
        if (gateModeAttachment == nullptr || nextMode == displayedGateMode)
            return;

        setGateMode(nextMode);
        const juce::ScopedValueSetter<bool> guard(
            updatingGateModeParameter, true);
        gateModeAttachment->setValueAsCompleteGesture(
            static_cast<float>(nextMode));
    }

    void mouseEnter(const juce::MouseEvent& event) override
    {
        if (showHelp == nullptr)
            return;

        const auto isWithin = [](juce::Component* component,
                                 const juce::Component& owner)
        {
            for (auto* current = component; current != nullptr;
                 current = current->getParentComponent())
                if (current == &owner)
                    return true;
            return false;
        };
        juce::String controlTitle;
        const std::array<juce::Slider*, 11> sequencerSliders
        {{ &rateSlider, &startSlider, &endSlider,
           &attackSlider, &releaseSlider, &peakSlider,
           &moveSlider, &shortGateSlider, &longGateSlider, &gateAttackSlider, &gateReleaseSlider }};
        for (auto* slider : sequencerSliders)
            if (isWithin(event.eventComponent, *slider))
            {
                controlTitle = slider->getName().trim();
                break;
            }

        for (auto* component = event.eventComponent;
             component != nullptr && component != this;
             component = component->getParentComponent())
        {
            if (auto* tooltipClient = dynamic_cast<juce::TooltipClient*>(component))
            {
                const auto tooltip = tooltipClient->getTooltip();
                if (tooltip.isNotEmpty())
                {
                    auto title = controlTitle.isNotEmpty()
                        ? controlTitle : component->getName().trim();
                    if (title.isEmpty())
                        if (auto* label = dynamic_cast<juce::Label*>(component))
                            title = label->getText().trim();
                    if (title.isEmpty())
                        title = "Sequencer";
                    showHelp(parameterHelp(title, tooltip));
                    return;
                }
            }
        }
    }

    void configureKnob(juce::Slider& slider, double minimum,
                       double maximum, double interval)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
        slider.setRange(minimum, maximum, interval);
        slider.setMouseDragSensitivity(80);
        slider.setColour(juce::Slider::rotarySliderFillColourId,
                         knobIndicatorColour);
        slider.setColour(juce::Slider::textBoxTextColourId, knobValueColour);
        slider.setColour(juce::Slider::textBoxBackgroundColourId,
                         juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxOutlineColourId,
                         juce::Colours::transparentBlack);
    }

    void updateSequencerControlEnablement()
    {
        const auto* master = processor.parameters.getRawParameterValue("sequencerMasterEnabled");
        const auto* bank = processor.parameters.getRawParameterValue(
            vortex::sequencer::bankId("sequencerEnabled", bankIndex));
        const bool shouldEnable = master != nullptr && master->load() >= 0.5f
            && bank != nullptr && bank->load() >= 0.5f;
        const bool gateOn = displayedGateMode >= 0 && displayedGateMode != 3;
        const bool timingOn = shouldEnable || (bankIndex == 0 && gateOn);
        if (controlEnablementInitialized && sequencerControlsEnabled == shouldEnable
            && timingControlsEnabled == timingOn && gateControlsEnabled == gateOn)
            return;

        controlEnablementInitialized = true;
        sequencerControlsEnabled = shouldEnable;
        timingControlsEnabled = timingOn;
        gateControlsEnabled = gateOn;
        const auto setState = [](juce::Component& control, bool editable, bool lit, bool iconOnly = false)
        {
            control.getProperties().set("sequencerDimmed", ! lit);
            control.setEnabled(editable);
            // Text is drawn with the common disabled ink; only icon-only controls
            // use component opacity. Gate controls remain editable even when dim.
            control.setAlpha(! lit && iconOnly ? sequencerDisabledOpacity : 1.0f);
            control.repaint();
        };
        for (auto* control : std::array<juce::Component*, 9> {{
            &hostSync, &directionBox, &directionModeBox, &rateSlider, &startSlider, &endSlider,
            &startLabel, &endLabel, &rangeLinkButton }})
            setState(*control, timingOn, timingOn, control == &rangeLinkButton);
        for (auto* control : std::array<juce::Component*, 14> {{
            &bipolarButton, &waveformBox, &userSequenceBox,
            &attackSlider, &releaseSlider, &peakSlider, &moveSlider,
            &attackLabel, &releaseLabel, &peakLabel, &moveLabel,
            &nudgeLeft, &nudgeRight, &targets }})
            setState(*control, shouldEnable || (control==&targets && envView), shouldEnable,
                     control == &nudgeLeft || control == &nudgeRight);
        for (auto* control : std::array<juce::Component*, 10> {{
            &gateNudgeLeft, &gateNudgeRight, &shortGateLabel, &longGateLabel,
            &shortGateSlider, &longGateSlider, &gateAttackLabel, &gateReleaseLabel,
            &gateAttackSlider, &gateReleaseSlider }})
            setState(*control, true, gateOn,
                     control == &gateNudgeLeft || control == &gateNudgeRight);
        // The shared grid paints its modulation and Gate rows independently.
        for (auto& button : gateModeButtons)
            setState(button, true, true);
        repaint();
    }

    void configureVerticalSlider(juce::Slider& slider, double minimum,
                                 double maximum, double interval)
    {
        slider.setSliderStyle(juce::Slider::LinearVertical);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange(minimum, maximum, interval);
        slider.setMouseDragSensitivity(80);
        slider.setColour(juce::Slider::rotarySliderFillColourId,
                         knobIndicatorColour);
    }

    std::unique_ptr<SliderAttachment> makeSliderAttachment(
        const juce::String& id, DetentedSlider& slider)
    {
        if (processor.isMidiLearnTarget(id))
            slider.getProperties().set("midiLearnId", id);
        auto attachment = std::make_unique<SliderAttachment>(processor.parameters, id, slider);
        if (auto* parameter = processor.parameters.getParameter(id))
            slider.configureSmoothTravel(*parameter);
        slider.configureBipolarDetent();
        return attachment;
    }

    void configureSavedReset(DetentedSlider& slider, juce::String id)
    {
        if (auto* parameter = processor.parameters.getParameter(id))
        {
            const double initValue = parameter->convertFrom0to1(parameter->getDefaultValue());
            slider.onInitReset = [&slider, initValue]
            {
                slider.setValue(initValue, juce::sendNotificationSync);
            };
        }
        slider.onSavedStateReset = [this, &slider, id = std::move(id)]
        {
            const auto saved = processor.getSavedParameterValue(id);
            if (! saved.has_value())
                return false;
            slider.setValue(*saved, juce::sendNotificationSync);
            return true;
        };
    }

    void updateAccent()
    {
        accent = processor.sequencerColour(bankIndex);
        grid.setAccent(accent);
        updateTargetHighlights();
        repaint();
    }

    void updateAnimatedControls()
    {
        const auto update = [this](DetentedSlider& slider,
                                   const juce::String& parameterId)
        {
            const auto value = animateButton.getToggleState()
                ? processor.getSequencerAnimatedNormalised(parameterId)
                : std::nullopt;
            auto& sliderProperties = slider.getProperties();
            if (value.has_value())
            {
                const float displayPosition = slider.animationPosition(processor.parameters.getParameter(parameterId), *value);
                const bool changed = ! sliderProperties.contains("animatedNormalised")
                    || std::abs(static_cast<float>(
                           sliderProperties["animatedNormalised"]) - displayPosition)
                           > 0.000001f;
                if (changed)
                {
                    sliderProperties.set("animatedNormalised", displayPosition);
                    slider.repaint();
                }
            }
            else if (sliderProperties.contains("animatedNormalised"))
            {
                sliderProperties.remove("animatedNormalised");
                slider.repaint();
            }
        };
        update(attackSlider, vortex::sequencer::bankId("sequencerAttack", bankIndex));
        update(releaseSlider, vortex::sequencer::bankId("sequencerRelease", bankIndex));
        update(peakSlider, vortex::sequencer::bankId("sequencerPeak", bankIndex));
        update(moveSlider, vortex::sequencer::bankId("sequencerMove", bankIndex));
        update(startSlider, vortex::sequencer::bankId("sequencerStart", bankIndex));
        update(endSlider, vortex::sequencer::bankId("sequencerEnd", bankIndex));
        update(shortGateSlider, "sequencerGateShortLength");
        update(longGateSlider, "sequencerGateLongLength");
        update(gateAttackSlider, "sequencerGateAttack");
        update(gateReleaseSlider, "sequencerGateRelease");
        for(size_t i=0;i<envKnobs.size();++i) update(envKnobs[i],envIds[i]);
    }

    void refreshUserSequences()
    {
        auto files = processor.listUserSequences();
        if (files == userSequenceFiles) return;
        userSequenceFiles = std::move(files);
        userSequenceBox.clear(juce::dontSendNotification);
        for (int index = 0; index < userSequenceFiles.size(); ++index)
            userSequenceBox.addItem(userSequenceFiles[index].getFileNameWithoutExtension(), index + 1);
        userSequenceBox.setTextWhenNothingSelected("USER");
        displayedUserSequence = processor.getSelectedUserSequence(bankIndex);
        userSequenceBox.setSelectedItemIndex(userSequenceFiles.indexOf(displayedUserSequence), juce::dontSendNotification);
    }

    void loadSelectedUserSequence()
    {
        const int index = userSequenceBox.getSelectedItemIndex();
        if (juce::isPositiveAndBelow(index, userSequenceFiles.size()))
            processor.selectUserSequence(userSequenceFiles[index], true, bankIndex);
        displayedUserSequence = processor.getSelectedUserSequence(bankIndex);
        userSequenceBox.setSelectedItemIndex(userSequenceFiles.indexOf(displayedUserSequence), juce::dontSendNotification);
        grid.repaint();
    }

    void saveUserSequence()
    {
        if (sequenceChooserActive) return;
        sequenceChooserActive = true;
        sequenceFileChooser = std::make_unique<juce::FileChooser>(
            "Save Vortex User Sequence",
            VortexAudioProcessor::getSequencesDirectory()
                .getChildFile("New Sequence.vortexseq"), "*.vortexseq");
        const juce::Component::SafePointer<SequencerPanel> safeThis(this);
        sequenceFileChooser->launchAsync(
            juce::FileBrowserComponent::saveMode
                | juce::FileBrowserComponent::canSelectFiles,
            [safeThis](const juce::FileChooser& chooser)
            {
                const auto chosenFile = chooser.getResult();
                juce::MessageManager::callAsync([safeThis, chosenFile]() mutable
                {
                    if (safeThis == nullptr)
                        return;
                    safeThis->sequenceChooserActive = false;
                    safeThis->sequenceFileChooser.reset();
                    auto file = chosenFile;
                    if (file == juce::File())
                        return;
                    if (! file.hasFileExtension(".vortexseq"))
                        file = file.withFileExtension(".vortexseq");
                    auto xml = std::make_unique<juce::XmlElement>(
                        "VortexSequence");
                    xml->setAttribute("gateShort",
                        safeThis->shortGateSlider.getValue());
                    xml->setAttribute("gateLong",
                        safeThis->longGateSlider.getValue());
                    xml->setAttribute("gateAttack", safeThis->gateAttackSlider.getValue());
                    xml->setAttribute("gateRelease", safeThis->gateReleaseSlider.getValue());
                    for (int step = 0; step < vortex::sequencer::stepCount;
                         ++step)
                    {
                        auto* element = xml->createNewChildElement("Step");
                        element->setAttribute("index", step);
                        const auto read = [&safeThis](const juce::String& id)
                        {
                            auto* parameter = safeThis->processor.parameters
                                .getParameter(id);
                            return parameter != nullptr
                                ? parameter->convertFrom0to1(parameter->getValue())
                                : 0.0f;
                        };
                        element->setAttribute("value", read(
                            vortex::sequencer::stepParameterId(step, safeThis->bankIndex)));
                        element->setAttribute("gate", read(
                            vortex::sequencer::gateStepParameterId(step)));
                    }
                    if (xml->writeTo(file))
                        safeThis->refreshUserSequences();
                });
            });
    }

    VortexAudioProcessor& processor;
    const int bankIndex;
    std::function<void(juce::Graphics&, juce::Rectangle<float>)> paintSurround;
    std::function<void(const juce::String&)> showHelp;
    LookAndFeel patternMenuLookAndFeel { true };
    StepGrid grid;
    TargetList targets, envTargets;
    EnvelopeGraph envGraph;
    dca::compactRadio::LedLabelToggle envViewButton, envPowerButton;
    juce::ToggleButton envSource;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> envPowerAttachment,envSourceAttachment;
    std::array<DetentedSlider,6> envKnobs;
    std::array<ParameterDragLabel,6> envLabels;
    std::array<std::unique_ptr<SliderAttachment>,6> envAttachments;
    const std::array<const char*,6> envIds {"envSensitivity","envAttack","envRelease","envHP","envLP","envDepth"};
    bool envView=false;
    dca::compactRadio::LedLabelToggle hostSync;
    dca::compactRadio::LedLabelToggle bipolarButton;
    dca::compactRadio::LedLabelToggle animateButton;
    std::array<dca::compactRadio::LedLabelToggle, 4> gateModeButtons;
    std::array<dca::compactRadio::LedLabelToggle, 3> bankButtons, bankPowerButtons;
    CircularTextToggle rangeLinkButton;
    juce::uint32 lastUserRefresh = 0;
    int displayedWaveform = -1;
    juce::File displayedUserSequence;
    SteppedComboBox waveformBox;
    SteppedComboBox userSequenceBox;
    SteppedComboBox directionBox, directionModeBox;
    juce::ToggleButton nudgeLeft;
    juce::ToggleButton nudgeRight;
    juce::ToggleButton gateNudgeLeft;
    juce::ToggleButton gateNudgeRight;
    DetentedSlider rateSlider;
    DetentedSlider startSlider;
    DetentedSlider endSlider;
    DetentedSlider attackSlider;
    DetentedSlider releaseSlider;
    DetentedSlider peakSlider;
    DetentedSlider moveSlider;
    DetentedSlider shortGateSlider;
    DetentedSlider longGateSlider;
    DetentedSlider gateAttackSlider, gateReleaseSlider;
    std::array<juce::Label, 1> headingHelpAreas;
    ParameterDragLabel startLabel;
    ParameterDragLabel endLabel;
    ParameterDragLabel attackLabel;
    ParameterDragLabel releaseLabel;
    ParameterDragLabel peakLabel;
    ParameterDragLabel moveLabel;
    ParameterDragLabel shortGateLabel;
    ParameterDragLabel longGateLabel;
    ParameterDragLabel gateAttackLabel, gateReleaseLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        hostSyncAttachment, rangeLinkAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 3> bankPowerAttachments;
    std::unique_ptr<juce::ParameterAttachment> bipolarModeAttachment,
        negativeModeAttachment, gateModeAttachment;
    std::unique_ptr<dca::SortedChoiceAttachment> directionAttachment, directionModeAttachment;
    std::unique_ptr<SliderAttachment> rateAttachment, startAttachment,
        endAttachment, attackAttachment, releaseAttachment, peakAttachment,
        moveAttachment, shortGateAttachment, longGateAttachment, gateAttackAttachment, gateReleaseAttachment;
    juce::Array<juce::File> userSequenceFiles;
    std::unique_ptr<juce::FileChooser> sequenceFileChooser;
    bool sequenceChooserActive = false;
    juce::Colour accent { 0xff34d6c6 };
    int linkedRangeLength = vortex::sequencer::stepCount - 1;
    int displayedPolarityMode = -1;
    int displayedGateMode = -1;
    bool updatingPolarityParameters = false;
    bool updatingGateModeParameter = false;
    bool updatingLinkedRange = false;
    bool sequencerControlsEnabled = true;
    bool timingControlsEnabled = true;
    bool gateControlsEnabled = true;
    bool controlEnablementInitialized = false;
};

void VortexAudioProcessorEditor::TwoLineHelpLabel::paint(juce::Graphics& g)
{
    const auto original = getText();
    const auto lineBreak = original.indexOfChar('\n');
    const auto bounds = getLocalBounds().reduced(0, 1);
    const auto helpFont = getFont();

    g.setFont(helpFont);
    g.setColour(findColour(juce::Label::textColourId)
        .withMultipliedAlpha(isEnabled() ? 1.0f : 0.5f));

    // Existing help producers use TITLE + newline + description. Display
    // them inline as "TITLE | Description", wrapping only if necessary.
    juce::String text;
    if (lineBreak >= 0)
    {
        const auto title = original.substring(0, lineBreak).trim();
        const auto description = original.substring(lineBreak + 1)
            .replaceCharacter('\n', ' ').replaceCharacter('\r', ' ').trim();
        text = title + (title.isNotEmpty() && description.isNotEmpty()
                            ? " | " : "") + description;
    }
    else
    {
        text = original.replaceCharacter('\r', ' ').trim();
    }

    const auto textWidth = [&helpFont](const juce::String& line)
    {
        return juce::GlyphArrangement::getStringWidth(helpFont, line);
    };
    const auto availableWidth = static_cast<float>(bounds.getWidth());
    if (textWidth(text) <= availableWidth)
    {
        // Short help uses the full height and the original font size.
        g.drawText(text, bounds, juce::Justification::centredLeft, false);
        return;
    }

    // Find a natural word boundary for a maximum of two lines; never
    // change the font size or let JUCE produce an accidental third line.
    int splitAt = -1;
    for (int i = 0; i < text.length(); ++i)
        if (text[i] == ' '
            && textWidth(text.substring(0, i)) <= availableWidth)
            splitAt = i;

    if (splitAt < 1)
    {
        // Defensive fallback for an unusually long unbroken token.
        g.drawFittedText(text, bounds, juce::Justification::centredLeft,
                         1, 1.0f);
        return;
    }

    const auto firstText = text.substring(0, splitAt).trimEnd();
    auto secondText = text.substring(splitAt + 1).trimStart();
    if (textWidth(secondText) > availableWidth)
    {
        // Long descriptions still occupy only two rows; truncate only
        // the exceptional case that would overflow both available rows.
        const juce::String ellipsis("...");
        int endAt = -1;
        for (int i = 0; i < secondText.length(); ++i)
            if (secondText[i] == ' '
                && textWidth(secondText.substring(0, i) + ellipsis)
                    <= availableWidth)
                endAt = i;
        secondText = (endAt > 0
            ? secondText.substring(0, endAt).trimEnd() : juce::String())
            + ellipsis;
    }

    auto firstRow = bounds;
    firstRow.setHeight(bounds.getHeight() / 2);
    const auto secondRow = bounds.withTrimmedTop(firstRow.getHeight());
    g.drawText(firstText, firstRow, juce::Justification::centredLeft, false);
    g.drawText(secondText, secondRow,
               juce::Justification::centredLeft, false);
}

void VortexAudioProcessorEditor::PresetDisplayLabel::paint(
    juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(findColour(juce::Label::backgroundColourId));
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(findColour(juce::Label::outlineColourId));
    g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
    g.setColour(isEnabled()
        ? findColour(juce::Label::textColourId)
        : findColour(juce::Label::textColourId).darker(0.45f));
    g.setFont(getFont());
    g.drawFittedText(getText(), getLocalBounds().reduced(6, 1),
                     getJustificationType(), 1, 0.72f);
}

void VortexAudioProcessorEditor::PresetDisplayLabel::mouseDown(
    const juce::MouseEvent& event)
{
    if (isEnabled() && event.mods.isLeftButtonDown() && onShowMenu != nullptr)
        onShowMenu();
}

void VortexAudioProcessorEditor::PresetDisplayLabel::mouseWheelMove(
    const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (! isEnabled() || onStep == nullptr
        || std::abs(wheel.deltaY) < 0.0001f)
        return;

    const int direction = wheel.deltaY > 0.0f ? -1 : 1;
    const auto now = juce::Time::getMillisecondCounter();
    if (direction == lastWheelDirection && now - lastWheelTimeMs < 100u)
        return;

    lastWheelDirection = direction;
    lastWheelTimeMs = now;
    onStep(direction);
}

void VortexAudioProcessorEditor::ParameterDragLabel::setTargetAppearance(
    bool assigned, juce::Colour accent)
{
    if (targetAssigned == assigned && targetAccent == accent)
        return;

    targetAssigned = assigned;
    targetAccent = accent;
    setColour(juce::Label::textColourId,
              targetAssigned ? targetAccent : templateTheme::ink(*this, unassignedColour));
    repaint();
}

void VortexAudioProcessorEditor::ParameterDragLabel::setUnassignedColour(
    juce::Colour colour)
{
    unassignedColour = colour;
    setColour(juce::Label::textColourId,
              targetAssigned ? targetAccent : templateTheme::ink(*this, unassignedColour));
    repaint();
}

void VortexAudioProcessorEditor::ParameterDragLabel::refreshThemeColour()
{
    setColour(juce::Label::textColourId, targetAssigned ? targetAccent : templateTheme::ink(*this, unassignedColour));
    repaint();
}

void VortexAudioProcessorEditor::ParameterDragLabel::paint(
    juce::Graphics& graphics)
{
    if (findParentComponentOfClass<SequencerPanel>() != nullptr)
    {
        const auto parameterId = parameterIdProvider != nullptr
            ? parameterIdProvider() : juce::String();
        const bool draggable = vortex::sequencer::targetChoiceForParameter(
            parameterId) > 0;
        if (! draggable)
        {
            if (! dragHandleOnly)
                juce::Label::paint(graphics);
            return;
        }

        auto colour = targetAssigned ? targetAccent : templateTheme::ink(*this, knobLabelColour);
        if (sequencerDimmed(*this))
            colour = sequencerDisabledText(*this);
        else if (! isEnabled())
            colour = colour.darker(0.42f);

        const auto caption = dragHandleOnly ? juce::String()
                                            : getText().trim();
        graphics.setColour(colour);
        const auto labelFont = getFont();
        graphics.setFont(labelFont);
        if (caption.isEmpty())
        {
            graphics.drawFittedText("::", getLocalBounds(),
                                    juce::Justification::centred, 1, 0.72f);
            return;
        }

        // Keep the caption itself centred over its knob.  The drag marker belongs
        // to this same label component, but sits one measured space outside the
        // centred caption so it cannot pull the visible control name sideways.
        if (fixedCaptionWidth)
            graphics.drawText(caption, getLocalBounds(), getJustificationType(), false);
        else
            graphics.drawFittedText(caption, getLocalBounds(), getJustificationType(), 1, 0.72f);
        const float captionWidth = juce::GlyphArrangement::getStringWidth(
            labelFont, caption);
        const float markerAdvance = juce::GlyphArrangement::getStringWidth(
            labelFont, "::");
        const float gap = juce::GlyphArrangement::getStringWidth(labelFont, " ");
        const float captionLeft = static_cast<float>(getWidth()) * 0.5f
                                - captionWidth * 0.5f;
        const float markerX = dragHandleRight
            ? captionLeft + captionWidth + gap
            : captionLeft - gap - markerAdvance;
        // Give the glyphs a little drawing room beyond their typographic advance;
        // otherwise JUCE can clip the outer colon at small GUI scales.
        constexpr float markerPadding = 2.0f;
        const int markerLeft = juce::roundToInt(markerX - markerPadding);
        const int markerWidth = juce::jmax(
            1, juce::roundToInt(markerAdvance + markerPadding * 2.0f));
        graphics.drawText("::", markerLeft, 0, markerWidth, getHeight(),
                          getJustificationType(), false);
        return;
    }

    const auto parameterId = parameterIdProvider != nullptr
        ? parameterIdProvider() : juce::String();
    const bool draggable = vortex::sequencer::targetChoiceForParameter(
        parameterId) > 0;
    if (! draggable)
    {
        if (! dragHandleOnly)
            juce::Label::paint(graphics);
        return;
    }

    auto colour = targetAssigned ? targetAccent : templateTheme::ink(*this, unassignedColour);
    if (! isEnabled())
        colour = templateTheme::ink(*this, juce::Colour(0xff686e75));

    const auto caption = dragHandleOnly ? juce::String()
                                        : getText().trim();
    graphics.setColour(colour);
    auto labelFont = getFont();
    graphics.setFont(labelFont);
    if (caption.isEmpty())
    {
        graphics.drawText("::", getLocalBounds(), juce::Justification::centred, false);
        return;
    }

    const float cw=juce::GlyphArrangement::getStringWidth(labelFont, caption);
    const float mw=juce::GlyphArrangement::getStringWidth(labelFont, "::");
    const float gap=juce::GlyphArrangement::getStringWidth(labelFont, " ");
    const float available=static_cast<float>(getWidth());
    const float minimum=dragHandleRight?1.0f:mw+gap+1.0f;
    const float maximum=available-cw-(dragHandleRight?mw+gap+1.0f:1.0f);
    const float left=juce::jlimit(minimum,juce::jmax(minimum,maximum),(available-cw)*.5f);
    const int x=juce::roundToInt(left);
    graphics.drawText(caption,x,0,getWidth()-x,getHeight(),juce::Justification::centredLeft,false);
    const float markerLeft=dragHandleRight?left+cw+gap-1.0f:left-gap-mw-1.0f;
    const int markerX=juce::jmax(0,juce::roundToInt(markerLeft));
    graphics.drawText("::",markerX,0,juce::roundToInt(mw+2.0f),getHeight(),juce::Justification::centred,false);
}

void VortexAudioProcessorEditor::ParameterDragLabel::mouseDrag(
    const juce::MouseEvent& event)
{
    if (event.getDistanceFromDragStart() < 4)
        return;
    const auto parameterId = parameterIdProvider != nullptr
        ? parameterIdProvider() : juce::String();
    if (vortex::sequencer::targetChoiceForParameter(parameterId) <= 0)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
        if (! container->isDragAndDropActive())
            container->startDragging(
                juce::var(juce::String(sequencerTargetDragPrefix) + parameterId),
                this);
}

VortexAudioProcessorEditor::LookAndFeel::LookAndFeel(
    bool compactPopupFont, bool zoomPopup)
    : useCompactPopupFont(compactPopupFont), useZoomPopup(zoomPopup)
{
    setColour(juce::Slider::textBoxTextColourId, knobValueColour);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff14181d));
    setColour(juce::PopupMenu::textColourId, knobValueColour);
    setColour(juce::PopupMenu::highlightedBackgroundColourId,
              juce::Colour(0xff2a3037));
    setColour(juce::PopupMenu::highlightedTextColourId,
              knobValueColour);
}

void VortexAudioProcessorEditor::LookAndFeel::setThemePalette(const templateTheme::Palette& palette)
{
    componentPalette = &palette;
    setColour(juce::Slider::textBoxTextColourId, templateTheme::colour(palette,templateTheme::value));
    setColour(juce::PopupMenu::backgroundColourId, templateTheme::colour(palette,templateTheme::menuBackground));
    setColour(juce::PopupMenu::textColourId, templateTheme::colour(palette,templateTheme::value));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, templateTheme::colour(palette,templateTheme::menuHighlight));
    setColour(juce::PopupMenu::highlightedTextColourId, templateTheme::colour(palette,templateTheme::value));
}

juce::Font VortexAudioProcessorEditor::LookAndFeel::getPopupMenuFont()
{
    auto font = juce::LookAndFeel_V4::getPopupMenuFont();
    if (useCompactPopupFont)
        font.setHeight(juce::jmax(9.0f, font.getHeight() - 1.5f));
    return font;
}

juce::Font VortexAudioProcessorEditor::LookAndFeel::getComboBoxFont(
    juce::ComboBox& box)
{
    auto font = juce::LookAndFeel_V4::getComboBoxFont(box);
    if (static_cast<bool>(box.getProperties().getWithDefault(
            "compactClosedCombo", false)))
        font.setHeight(font.getHeight() * 0.85f);
    if (static_cast<bool>(box.getProperties().getWithDefault(
            "fixed10_5Combo", false)))
        font.setHeight(10.5f);
    return font;
}

void VortexAudioProcessorEditor::LookAndFeel::drawComboBoxTextWhenNothingSelected(
    juce::Graphics& g, juce::ComboBox& box, juce::Label& label)
{
    // JUCE paints the empty caption in ComboBox coordinates, whereas a
    // selected value is painted at the child label's actual origin.
    if (box.getName() == "User Sequence"
        && static_cast<bool>(box.getProperties().getWithDefault("compactClosedCombo", false)))
    {
        const juce::Graphics::ScopedSaveState saved(g);
        g.setOrigin(label.getX(), label.getY());
        if (sequencerDimmed(box))
        {
            // Match the selected-value label's disabled ink and text bounds.
            // JUCE's native placeholder uses a different shade, so bypass it
            // only while this USER selector is visually dimmed.
            g.setColour(sequencerDisabledText(label));
            g.setFont(label.getFont());
            g.drawFittedText(box.getTextWhenNothingSelected(),
                             label.getBorderSize().subtractedFrom(label.getLocalBounds()),
                             label.getJustificationType(), 1, label.getMinimumHorizontalScale());
        }
        else
            juce::LookAndFeel_V4::drawComboBoxTextWhenNothingSelected(g, box, label);
        return;
    }
    juce::LookAndFeel_V4::drawComboBoxTextWhenNothingSelected(g, box, label);
}

void VortexAudioProcessorEditor::LookAndFeel::drawLabel(juce::Graphics& g, juce::Label& label)
{
    if (! sequencerDimmed(label) || label.isBeingEdited())
    {
        juce::LookAndFeel_V4::drawLabel(g, label);
        return;
    }
    g.fillAll(label.findColour(juce::Label::backgroundColourId));
    g.setColour(sequencerDisabledText(label));
    g.setFont(label.getFont());
    g.drawFittedText(label.getText(), label.getBorderSize().subtractedFrom(label.getLocalBounds()),
                     label.getJustificationType(), 1, label.getMinimumHorizontalScale());
}

// The compact controls need a much smaller right-hand arrow reservation
// than the native 30 px. Use the same geometry for painting and text layout.
namespace { constexpr int compactComboArrowSpace = 18; }
void VortexAudioProcessorEditor::LookAndFeel::drawComboBox(
    juce::Graphics& g, int width, int height, bool down, int bx, int by,
    int bw, int bh, juce::ComboBox& box)
{
    const ScopedSequencerGraphicsDim dim(g, box);
    if (!static_cast<bool>(box.getProperties().getWithDefault("compactClosedCombo", false)))
    {
        juce::LookAndFeel_V4::drawComboBox(g,width,height,down,bx,by,bw,bh,box);
        return;
    }
    const juce::Rectangle<float> bounds(0.0f,0.0f,static_cast<float>(width),static_cast<float>(height));
    const float radius = 3.0f;
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(bounds,radius);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(bounds.reduced(0.5f),radius,1.0f);
    const float x = static_cast<float>(width) - 10.0f, y = static_cast<float>(height) * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath(x-5.5f,y-2.0f);
    chevron.lineTo(x,y+3.0f);
    chevron.lineTo(x+5.5f,y-2.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId).withAlpha(box.isEnabled()?0.9f:0.2f));
    g.strokePath(chevron,juce::PathStrokeType(2.0f));
}

void VortexAudioProcessorEditor::LookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    if (!static_cast<bool>(box.getProperties().getWithDefault("compactClosedCombo", false)))
    {
        juce::LookAndFeel_V4::positionComboBoxText(box,label);
        return;
    }
    label.setBounds(2,1,juce::jmax(0,box.getWidth()-compactComboArrowSpace-2),juce::jmax(0,box.getHeight()-2));
    label.setBorderSize(juce::BorderSize<int>(0,1,0,1));
    label.setFont(getComboBoxFont(box));
}

juce::Label* VortexAudioProcessorEditor::LookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* label = juce::LookAndFeel_V4::createSliderTextBox(slider);
    const bool isMainDial = static_cast<bool>(slider.getProperties()
        .getWithDefault("mainDialValue", false));
    // One fixed size for every visible main-dial value; no shrink-to-fit.
    label->setFont(juce::Font(juce::FontOptions(isMainDial ? 10.5f : 12.5f)));
    if (isMainDial) label->setMinimumHorizontalScale(1.0f);
    return label;
}

void VortexAudioProcessorEditor::LookAndFeel::drawRotarySlider(
    juce::Graphics& g, int x, int y, int width, int height,
    float position, float startAngle, float endAngle, juce::Slider& slider)
{
    const ScopedSequencerGraphicsDim dim(g, slider);
    if (slider.getProperties().contains("animatedNormalised"))
        position = juce::jlimit(0.0f, 1.0f, static_cast<float>(
            slider.getProperties()["animatedNormalised"]));
    const auto knobExtent = static_cast<float>(juce::jmin(width, height));
    const auto standardRadius = knobExtent * 0.40f + 2.0f;
    const auto radius = static_cast<bool>(slider.getProperties().getWithDefault(
        "afterglowTopBarKnob", false))
        ? juce::jmin(standardRadius, knobExtent * 0.5f - 2.0f)
        : standardRadius;
    const auto centre = juce::Point<float>(static_cast<float>(x + width) * 0.5f,
                                           static_cast<float>(y + height) * 0.5f);
    const auto angle = startAngle + position * (endAngle - startAngle);
    // Gate knobs remain editable in OFF but must use the same disabled
    // palette as an inactive modulation sequencer, not dimmed active ink.
    const bool enabled = slider.isEnabled() && ! sequencerDimmed(slider);
    const auto trackColour = enabled ? templateTheme::ink(*this, knobTrackColour) : templateTheme::ink(*this, juce::Colour(0xff25292e));
    const auto bodyColour = enabled ? templateTheme::ink(*this, knobBodyColour) : templateTheme::ink(*this, juce::Colour(0xff202328));
    auto indicatorColour = enabled ? ((static_cast<bool>(slider.getProperties().getWithDefault("themeHsl",false)) || static_cast<bool>(slider.getProperties().getWithDefault("themeLiteralIndicator",false)))
            ? slider.findColour(juce::Slider::rotarySliderFillColourId)
            : templateTheme::ink(*this, slider.findColour(juce::Slider::rotarySliderFillColourId)))
                                   : templateTheme::ink(*this, juce::Colour(0xff555b63));

    if (enabled && slider.isMouseOverOrDragging())
        indicatorColour = indicatorColour.brighter(0.10f);

    float fillStartAngle = startAngle;
    float fillEndAngle = angle;
    if (static_cast<bool>(slider.getProperties().getWithDefault("hasCentreDetent", false)))
    {
        const double centreDetent = static_cast<double>(slider.getProperties()
            .getWithDefault("centreDetentValue", 0.0));
        const auto normalisedCentre = static_cast<float>(slider.getNormalisableRange()
            .convertTo0to1(centreDetent));
        const float centreAngle = startAngle + normalisedCentre * (endAngle - startAngle);
        fillStartAngle = juce::jmin(angle, centreAngle);
        fillEndAngle = juce::jmax(angle, centreAngle);
    }

    constexpr float ringThickness = 2.0f;
    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius, radius,
                        0.0f, startAngle, endAngle, true);
    g.setColour(trackColour);
    g.strokePath(track, juce::PathStrokeType(ringThickness,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));

    if (std::abs(fillEndAngle - fillStartAngle) > 0.0001f)
    {
        juce::Path fill;
        fill.addCentredArc(centre.x, centre.y, radius, radius,
                           0.0f, fillStartAngle, fillEndAngle, true);
        g.setColour(indicatorColour);
        g.strokePath(fill, juce::PathStrokeType(ringThickness,
                                                 juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    g.setColour(bodyColour);
    g.fillEllipse(centre.x - radius * 0.72f,
                  centre.y - radius * 0.72f,
                  radius * 1.44f,
                  radius * 1.44f);
    g.setColour(indicatorColour);
    g.drawLine(centre.x, centre.y,
               centre.x + std::sin(angle) * radius * 0.58f,
               centre.y - std::cos(angle) * radius * 0.58f,
               2.0f);
}

void VortexAudioProcessorEditor::LookAndFeel::drawLinearSlider(
    juce::Graphics& graphics, int x, int y, int width, int height,
    float sliderPosition, float minSliderPosition, float maxSliderPosition,
    juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (slider.getProperties().contains("animatedNormalised"))
    {
        const float animated = juce::jlimit(
            0.0f, 1.0f, static_cast<float>(
                slider.getProperties()["animatedNormalised"]));
        sliderPosition = style == juce::Slider::LinearVertical
            ? static_cast<float>(y + height - 1)
                - animated * static_cast<float>(height - 2)
            : static_cast<float>(x + 1)
                + animated * static_cast<float>(width - 2);
    }
    if (style != juce::Slider::LinearVertical
        && style != juce::Slider::LinearHorizontal)
    {
        juce::LookAndFeel_V4::drawLinearSlider(
            graphics, x, y, width, height, sliderPosition,
            minSliderPosition, maxSliderPosition, style, slider);
        return;
    }

    const bool enabled = slider.isEnabled();
    const auto accent = enabled
        ? (static_cast<bool>(slider.getProperties().getWithDefault("themeLiteralIndicator", false))
            ? slider.findColour(juce::Slider::rotarySliderFillColourId)
            : templateTheme::ink(*this, slider.findColour(juce::Slider::rotarySliderFillColourId)))
        : templateTheme::ink(*this, juce::Colour(0xff555b63));
    if (style == juce::Slider::LinearHorizontal)
    {
        const float left = static_cast<float>(x + 1);
        const float right = static_cast<float>(x + width - 1);
        const float centreX = 0.5f * (left + right);
        const float centreY = static_cast<float>(y + height / 2);
        graphics.setColour(enabled
            ? templateTheme::ink(*this, juce::Colour(0xffb5bac0)).withAlpha(0.86f)
            : templateTheme::ink(*this, juce::Colour(0xff555b63)).withAlpha(0.58f));
        graphics.drawLine(left, centreY, right, centreY, 1.25f);
        graphics.drawLine(centreX, centreY - 4.0f,
                          centreX, centreY + 4.0f, 1.0f);
        graphics.setColour(accent);
        graphics.fillRoundedRectangle(sliderPosition - 2.0f,
                                      centreY - 6.0f,
                                      4.0f, 12.0f, 1.0f);
        return;
    }

    const float centreX = static_cast<float>(x + width / 2);
    const float top = static_cast<float>(y + 1);
    const float bottom = static_cast<float>(y + height - 1);
    const float centreY = 0.5f * (top + bottom);
    graphics.setColour(enabled
        ? templateTheme::ink(*this, knobTrackColour).withAlpha(0.90f)
        : templateTheme::ink(*this, juce::Colour(0xff555b63)).withAlpha(0.58f));
    graphics.drawLine(centreX, top, centreX, bottom, 1.25f);
    graphics.setColour(accent.withAlpha(enabled ? 0.92f : 0.42f));
    graphics.drawLine(centreX, centreY, centreX, sliderPosition, 2.6f);
    graphics.setColour(enabled
        ? templateTheme::ink(*this, knobTrackColour).withAlpha(0.90f)
        : templateTheme::ink(*this, juce::Colour(0xff555b63)).withAlpha(0.58f));
    graphics.drawLine(centreX - 4.0f, centreY,
                      centreX + 4.0f, centreY, 1.0f);
    graphics.setColour(accent);
    graphics.fillRoundedRectangle(centreX - 6.0f,
                                  sliderPosition - 2.0f,
                                  12.0f, 4.0f, 1.0f);
}

void VortexAudioProcessorEditor::LookAndFeel::drawToggleButton(
    juce::Graphics& g, juce::ToggleButton& button,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool ledOnly = static_cast<bool>(button.getProperties().getWithDefault("ledOnly", false));
    const bool statusLedOnly = static_cast<bool>(
        button.getProperties().getWithDefault("statusLedOnly", false));
    const bool snowflakeIcon = static_cast<bool>(
        button.getProperties().getWithDefault("snowflakeIcon", false));
    const bool listIcon = static_cast<bool>(
        button.getProperties().getWithDefault("listIcon", false));
    const bool themeGearIcon = static_cast<bool>(
        button.getProperties().getWithDefault("themeGearIcon", false));
    const int presetArrowDirection = static_cast<int>(
        button.getProperties().getWithDefault("presetArrowDirection", 0));
    const bool saveIcon = static_cast<bool>(
        button.getProperties().getWithDefault("saveIcon", false));
    const bool saveAsIcon = static_cast<bool>(
        button.getProperties().getWithDefault("saveAsIcon", false));
    const bool folderIcon = static_cast<bool>(
        button.getProperties().getWithDefault("folderIcon", false));
    const bool rangeLinkIcon = static_cast<bool>(
        button.getProperties().getWithDefault("rangeLinkIcon", false));
    const bool randomIcon = static_cast<bool>(
        button.getProperties().getWithDefault("randomIcon", false));
    const bool mixLockIcon = static_cast<bool>(
        button.getProperties().getWithDefault("mixLockIcon", false));
    const bool sequencerLabelStyle = static_cast<bool>(
        button.getProperties().getWithDefault("sequencerLabelStyle", false));
    const bool standardTextButton = static_cast<bool>(
        button.getProperties().getWithDefault("standardTextButton", false));
    const bool midiIcon = static_cast<bool>(button.getProperties().getWithDefault("midiLearnIcon", false));
    const bool yellowActive = static_cast<bool>(button.getProperties().getWithDefault("yellowActive", false));
    const bool active = static_cast<bool>(button.getProperties().getWithDefault(
        "animatedToggleState", button.getToggleState()));
    // Use the visual state for icon colours without disabling Gate editing.
    const bool dimmed = sequencerDimmed(button);
    const bool enabled = button.isEnabled() && ! dimmed;
    if (dimmed)
    {
        shouldDrawButtonAsHighlighted = false;
        shouldDrawButtonAsDown = false;
    }
    if (static_cast<bool>(button.getProperties().getWithDefault("compactRadioToggle", false)))
    {
        dca::compactRadio::draw(g, button, shouldDrawButtonAsHighlighted,
                                shouldDrawButtonAsDown, [this](juce::Colour c) { return templateTheme::ink(*this,c); });
        return;
    }
    auto activeColour = ledOnly ? templateTheme::ink(*this, juce::Colour(0xffff9363)) : templateTheme::ink(*this, controlAccentColour);
    const auto configuredColour = button.getProperties()
        .getWithDefault("activeColour", juce::var()).toString();
    if (configuredColour.isNotEmpty())
        activeColour = static_cast<bool>(button.getProperties().getWithDefault("levelPinLed", false))
            ? juce::Colour::fromString(configuredColour)
            : templateTheme::ink(*this, juce::Colour::fromString(configuredColour));

    if (shouldDrawButtonAsHighlighted)
        activeColour = activeColour.brighter(0.10f);
    if (shouldDrawButtonAsDown)
        activeColour = activeColour.darker(0.15f);

    if (rangeLinkIcon)
    {
        paintCircularLinkButton(g, button, active, enabled, shouldDrawButtonAsHighlighted,
                                shouldDrawButtonAsDown);
        return;
    }

    if (snowflakeIcon || listIcon || themeGearIcon || presetArrowDirection != 0
        || saveIcon || saveAsIcon || folderIcon
        || randomIcon || mixLockIcon || standardTextButton || midiIcon)
    {
        const auto buttonBounds = bounds.reduced(0.5f);
        if (! mixLockIcon)
        {
            g.setColour(active && enabled ? (yellowActive ? templateTheme::ink(*this, juce::Colour(0xff47432c)) : activeColour.darker(0.32f))
                                         : templateTheme::ink(*this, juce::Colour(0xff242a30)));
            g.fillRoundedRectangle(buttonBounds, 3.0f);
            g.setColour(active && enabled ? (yellowActive ? templateTheme::ink(*this, knobIndicatorColour) : activeColour.brighter(0.12f))
                                         : (shouldDrawButtonAsHighlighted
                                                ? templateTheme::ink(*this, knobLabelColour)
                                                : templateTheme::ink(*this, juce::Colour(0xff59616a))));
            g.drawRoundedRectangle(buttonBounds, 3.0f, 1.0f);
        }

        const auto iconColour = mixLockIcon
            ? (active && enabled ? activeColour
                                 : templateTheme::ink(*this, juce::Colour(0xff69717b)))
            : presetArrowDirection != 0
            ? templateTheme::ink(*this, knobIndicatorColour).withAlpha(enabled ? 0.9f : 0.2f)
            : (enabled
                   ? (active ? (yellowActive ? templateTheme::ink(*this, knobIndicatorColour).brighter(0.12f) : juce::Colours::white) : templateTheme::ink(*this, knobValueColour))
                   : templateTheme::ink(*this, knobLabelColour).darker(0.45f));
        g.setColour(! active && !dimmed && (randomIcon || midiIcon || standardTextButton)
                        ? templateTheme::ink(*this, knobLabelColour) : iconColour);
        if (mixLockIcon)
        {
            const auto centre = bounds.getCentre();
            const auto body = juce::Rectangle<float>(10.0f, 8.0f)
                .withCentre(centre.translated(0.0f, 2.5f));
            const auto shackle = juce::Rectangle<float>(7.0f, 8.0f)
                .withCentre(centre.translated(0.0f, -2.0f));
            g.drawRoundedRectangle(shackle, 3.5f, 1.5f);
            g.fillRoundedRectangle(body, 1.5f);
            g.setColour(templateTheme::ink(*this, juce::Colour(0xff242a30)));
            g.fillEllipse(centre.x - 1.0f, centre.y + 1.0f,
                          2.0f, 2.0f);
        }
        else if (midiIcon)
        {
            vortex::artwork::drawMidiLearnIcon(g, bounds, iconColour);
        }
        else if (randomIcon)
        {
            g.setFont(juce::Font(juce::FontOptions(
                15.0f, juce::Font::bold)));
            g.drawText("!!!", button.getLocalBounds(),
                       juce::Justification::centred, false);
        }
        else if (standardTextButton)
        {
            g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
            g.drawFittedText(button.getButtonText(),
                             (static_cast<bool>(button.getProperties().getWithDefault("hasSequencerPower", false))
                                 ? button.getLocalBounds().withTrimmedLeft(16)
                                 : button.getLocalBounds()).reduced(5, 2),
                             juce::Justification::centred, 1);
        }
        else if (snowflakeIcon)
        {
            const auto centre = bounds.getCentre();
            const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight())
                               * 0.275f;
            for (int axis = 0; axis < 3; ++axis)
            {
                const float angle = static_cast<float>(axis)
                                  * juce::MathConstants<float>::pi / 3.0f;
                const juce::Point<float> direction(std::cos(angle),
                                                    std::sin(angle));
                g.drawLine(centre.x - direction.x * radius,
                           centre.y - direction.y * radius,
                           centre.x + direction.x * radius,
                           centre.y + direction.y * radius, 1.5f);
            }
            g.fillEllipse(centre.x - 1.25f, centre.y - 1.25f, 2.5f, 2.5f);
        }
        else if (themeGearIcon)
        {
            templateTheme::drawGearIcon(g, bounds);
        }
        else if (listIcon)
        {
            const float left = bounds.getX() + bounds.getWidth() * 0.26f;
            const float lineLeft = bounds.getX() + bounds.getWidth() * 0.43f;
            const float lineRight = bounds.getRight() - bounds.getWidth() * 0.22f;
            for (int row = 0; row < 3; ++row)
            {
                const float y = bounds.getY() + bounds.getHeight()
                              * (0.31f + static_cast<float>(row) * 0.19f);
                g.fillEllipse(left - 1.25f, y - 1.25f, 2.5f, 2.5f);
                g.drawLine(lineLeft, y, lineRight, y, 1.5f);
            }
        }
        else if (presetArrowDirection != 0)
        {
            const auto centre = bounds.getCentre();
            const float arrowScale = static_cast<bool>(
                button.getProperties().getWithDefault(
                    "compactPresetArrow", false)) ? 0.75f : 1.0f;
            const float innerOffset = 2.0f * arrowScale;
            const float pointOffset = 3.0f * arrowScale;
            const float halfHeight = 7.0f * arrowScale;
            juce::Path arrow;
            if (presetArrowDirection < 0)
            {
                arrow.startNewSubPath(centre.x + innerOffset,
                                      centre.y - halfHeight);
                arrow.lineTo(centre.x - pointOffset, centre.y);
                arrow.lineTo(centre.x + innerOffset,
                             centre.y + halfHeight);
            }
            else
            {
                arrow.startNewSubPath(centre.x - innerOffset,
                                      centre.y - halfHeight);
                arrow.lineTo(centre.x + pointOffset, centre.y);
                arrow.lineTo(centre.x - innerOffset,
                             centre.y + halfHeight);
            }
            g.strokePath(arrow, juce::PathStrokeType(2.0f * arrowScale));
        }
        else if (folderIcon)
        {
            const auto icon = juce::Rectangle<float>(14.0f, 10.0f)
                .withCentre(bounds.getCentre().translated(0.0f, 1.0f));
            g.fillRoundedRectangle(icon, 1.5f);
            g.fillRect(icon.getX() + 1.5f, icon.getY() - 2.0f,
                       5.0f, 3.0f);
        }
        else
        {
            const auto icon = bounds.withSizeKeepingCentre(14.0f, 14.0f);

            g.drawRoundedRectangle(icon, 1.5f, 1.4f);
            g.fillRect(icon.getX() + 3.0f, icon.getY(),
                       icon.getWidth() - 6.0f, 5.0f);
            g.setColour(templateTheme::ink(*this, juce::Colour(0xff242a30)));
            g.fillRect(icon.getX() + 5.0f, icon.getY() + 1.0f,
                       icon.getWidth() - 9.0f, 3.0f);
            g.setColour(iconColour);
            g.drawRect(icon.getX() + 3.5f, icon.getBottom() - 7.0f,
                       icon.getWidth() - 7.0f, 5.0f, 1.2f);

            if (saveAsIcon)
            {
                const auto pencilStart = juce::Point<float>(
                    icon.getRight() - 4.0f, icon.getBottom() + 2.5f);
                const auto pencilEnd = juce::Point<float>(
                    icon.getRight() + 3.0f, icon.getBottom() - 4.5f);
                g.drawLine({ pencilStart, pencilEnd }, 2.8f);
                g.fillEllipse(pencilEnd.x - 1.6f, pencilEnd.y - 1.6f,
                              3.2f, 3.2f);
                g.drawLine(pencilStart.x - 1.3f, pencilStart.y + 1.3f,
                           pencilStart.x + 1.3f, pencilStart.y - 1.3f,
                           1.3f);
            }
        }
        return;
    }

    const bool centredLed = ledOnly || statusLedOnly;
    const float configuredLedDiameter = static_cast<float>(
        button.getProperties().getWithDefault("ledDiameter", -1.0f));
    const float diameter = configuredLedDiameter > 0.0f
                         ? configuredLedDiameter
                         : statusLedOnly
                           ? dca::compactRadio::smallSequencerDiameter
                           : ledOnly
                             ? juce::jmin(bounds.getWidth(), bounds.getHeight()) - 6.0f
                             : dca::compactRadio::labelLedDiameter(button);
    const juce::Font toggleFont(sequencerLabelStyle
        ? juce::FontOptions(10.5f, juce::Font::bold)
        : juce::FontOptions(11.0f));
    const float textWidth = statusLedOnly ? 0.0f
        : juce::GlyphArrangement::getStringWidth(toggleFont, button.getButtonText());
    const float contentWidth = diameter + 5.0f + textWidth;
    const float contentX = bounds.getCentreX() - contentWidth * 0.5f;
    const float fixedLedCentreX = static_cast<float>(button.getProperties()
        .getWithDefault("fixedLedCentreX", -1.0f));
    const juce::Point<float> centre = centredLed
        ? bounds.getCentre()
        : juce::Point<float>(fixedLedCentreX >= 0.0f
                                 ? fixedLedCentreX
                                 : contentX + diameter * 0.5f,
                             bounds.getCentreY());
    const auto ledBounds = juce::Rectangle<float>(diameter, diameter).withCentre(centre);
    const bool dimLabelLed = ! centredLed && sequencerLabelStyle && sequencerDimmed(button);
    if (dimLabelLed)
        g.beginTransparencyLayer(sequencerDisabledOpacity);
    if (active && enabled)
    {
        g.setColour(activeColour.withAlpha(0.20f));
        g.fillEllipse(dca::compactRadio::unclippedGlow(ledBounds, bounds));
    }

    if (statusLedOnly)
    {
        const auto disabledActiveColour = activeColour.darker(0.72f);
        g.setColour(enabled
            ? (active ? activeColour : templateTheme::ink(*this, juce::Colour(0xff343940)))
            : (active ? disabledActiveColour : templateTheme::ink(*this, juce::Colour(0xff282c31))));
        g.fillEllipse(ledBounds);
        g.setColour(enabled
            ? (active ? activeColour.brighter(0.30f) : templateTheme::ink(*this, juce::Colour(0xff596069)))
            : (active ? disabledActiveColour.brighter(0.12f)
                      : templateTheme::ink(*this, juce::Colour(0xff41474e))));
        g.drawEllipse(ledBounds, 1.0f);
        if (button.getButtonText().isNotEmpty())
        {
            g.setColour(enabled
                ? (active ? templateTheme::ink(*this, juce::Colour(0xff17201b)) : templateTheme::ink(*this, knobValueColour))
                : templateTheme::ink(*this, knobValueColour).darker(0.45f));
            g.setFont(juce::Font(juce::FontOptions(8.0f, juce::Font::bold)));
            g.drawText(button.getButtonText(), ledBounds.toNearestInt(),
                       juce::Justification::centred, false);
        }
        return;
    }

    if (ledOnly)
    {
        g.setColour(templateTheme::ink(*this, juce::Colour(0xff24282e)));
        g.fillEllipse(ledBounds);
        g.setColour(active ? activeColour : templateTheme::ink(*this, juce::Colour(0xff69717b)));
        g.drawEllipse(ledBounds, 1.0f);

        const float iconRadius = diameter * 0.285f;
        const float gapAngle = juce::MathConstants<float>::pi * 0.23f;
        juce::Path powerRing;
        powerRing.addCentredArc(centre.x, centre.y, iconRadius, iconRadius, 0.0f,
                               gapAngle,
                               juce::MathConstants<float>::twoPi - gapAngle,
                               true);
        g.strokePath(powerRing, juce::PathStrokeType(1.8f,
                                                     juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        g.drawLine(centre.x, centre.y - iconRadius * 0.82f,
                   centre.x, centre.y + iconRadius * 0.10f, 1.8f);
        return;
    }

    g.setColour(active ? activeColour : templateTheme::ink(*this, juce::Colour(0xff343940)));
    g.fillEllipse(ledBounds);
    g.setColour(active ? activeColour.brighter(0.30f) : templateTheme::ink(*this, juce::Colour(0xff596069)));
    g.drawEllipse(ledBounds, 1.0f);

    if (dimLabelLed)
        g.endTransparencyLayer();
    g.setColour(dimLabelLed ? sequencerDisabledText(button)
        : (button.isEnabled() ? button.findColour(juce::ToggleButton::textColourId)
                              : templateTheme::ink(*this, knobLabelColour).darker(0.35f)));
    g.setFont(toggleFont);
    const int textX = juce::roundToInt(fixedLedCentreX >= 0.0f
        ? centre.x + diameter * 0.5f + 5.0f
        : contentX + diameter + 5.0f);
    g.drawFittedText(button.getButtonText(), textX, 0,
                     juce::jmax(0, button.getWidth() - textX), button.getHeight(),
                     juce::Justification::centredLeft, 1);
}

void VortexAudioProcessorEditor::LookAndFeel::getIdealPopupMenuSectionHeaderSizeWithOptions(
    const juce::String& text, int standardMenuItemHeight,
    int& idealWidth, int& idealHeight, const juce::PopupMenu::Options& options)
{
    if (!useZoomPopup)
    {
        juce::LookAndFeel_V4::getIdealPopupMenuSectionHeaderSizeWithOptions(
            text, standardMenuItemHeight, idealWidth, idealHeight, options);
        return;
    }
    const int rowHeight = options.getStandardItemHeight() > 0
        ? options.getStandardItemHeight() : standardMenuItemHeight;
    getIdealPopupMenuItemSizeWithOptions(
        text, false, rowHeight,
        idealWidth, idealHeight, options);
    if (rowHeight > 0)
        idealHeight = rowHeight;
}

void VortexAudioProcessorEditor::LookAndFeel::drawPopupMenuItem(
    juce::Graphics& g, const juce::Rectangle<int>& area,
    bool isSeparator, bool isActive, bool isHighlighted, bool isTicked,
    bool hasSubMenu, const juce::String& text,
    const juce::String& shortcutKeyText, const juce::Drawable* icon,
    const juce::Colour* textColour)
{
    const auto insetArea = area.withTrimmedLeft(3).withTrimmedRight(3);
    juce::LookAndFeel_V4::drawPopupMenuItem(
        g, insetArea, isSeparator, isActive, isHighlighted, isTicked,
        hasSubMenu, text, shortcutKeyText, icon, textColour);
}

void VortexAudioProcessorEditor::LookAndFeel::drawPopupMenuSectionHeader(
    juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& sectionName)
{
    if (!useZoomPopup)
    {
        juce::LookAndFeel_V4::drawPopupMenuSectionHeader(g, area, sectionName);
        return;
    }
    auto font = getPopupMenuFont();
    const auto itemTextBounds = area.reduced(1);
    font.setHeight(juce::jmin(
        font.getHeight(),
        static_cast<float>(itemTextBounds.getHeight()) / 1.3f));
    g.setFont(font.boldened());
    g.setColour(findColour(juce::PopupMenu::headerTextColourId));
    g.drawFittedText(sectionName, area.reduced(12, 0),
                     juce::Justification::centredLeft, 1, 1.0f);
}

void VortexAudioProcessorEditor::LookAndFeel::drawPopupMenuBackground(
    juce::Graphics& g, int width, int height)
{
    g.fillAll(templateTheme::ink(*this, juce::Colour(0xff14181d)));
    g.setColour(getPopupBorderColour());
    g.drawRect(0, 0, width, height, 2);
}

juce::PopupMenu::Options
VortexAudioProcessorEditor::LookAndFeel::getOptionsForComboBoxPopupMenu(
    juce::ComboBox& box, juce::Label& label)
{
    return juce::PopupMenu::Options()
        .withTargetComponent(&box)
        .withTargetScreenArea(box.getScreenBounds())
        .withPreferredPopupDirection(
            juce::PopupMenu::Options::PopupDirection::downwards)
        .withMinimumWidth(box.getWidth())
        .withMaximumNumColumns(1)
        .withStandardItemHeight(label.getHeight());
}

// Same outlined-target, bottom-centred CC badge and click-to-learn GUI
// used in Transform v1.43.25. Does not intercept clicks off controls.
class VortexAudioProcessorEditor::MidiLearnOverlay final : public juce::Component
{
public:
    explicit MidiLearnOverlay(VortexAudioProcessorEditor& e) : editor(e)
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);
    }
    void refresh()
    {
        std::vector<Target> next;
        const auto add = [&](juce::Component& component, const juce::String& id,
                             juce::Rectangle<int> local, bool circle)
        {
            if (id.isEmpty() || ! component.isShowing() || ! component.isEnabled()
                || ! editor.processor.isMidiLearnTarget(id)) return;
            auto bounds = getLocalArea(&component, local).toFloat();
            if (bounds.isEmpty()) return;
            for (auto& t : next)
                // A pinned LEVEL and its mixer counterpart are separate hit areas,
                // even though they address exactly the same MIDI mapping.
                if (t.id == id && (! id.endsWith("Level") || t.bounds.intersects(bounds)))
                {
                    t.bounds = t.bounds.getUnion(bounds);
                    t.circle = false;
                    return;
                }
            next.push_back({ id, bounds, circle,
                editor.processor.getMidiLearnCC(id),
                editor.processor.getArmedMidiLearn() == id });
        };
        const auto scan = [&](const auto& self, juce::Component& parent) -> void
        {
            for (int i = 0; i < parent.getNumChildComponents(); ++i)
            {
                auto* child = parent.getChildComponent(i);
                if (child == this || ! child->isShowing()) continue;
                const auto id = child->getProperties().getWithDefault(
                    "midiLearnId", juce::var()).toString();
                if (id.isNotEmpty())
                {
                    if (auto* slider = dynamic_cast<juce::Slider*>(child))
                    {
                        const auto style = slider->getSliderStyle();
                        const bool rotary = style == juce::Slider::Rotary
                            || style == juce::Slider::RotaryHorizontalDrag
                            || style == juce::Slider::RotaryVerticalDrag
                            || style == juce::Slider::RotaryHorizontalVerticalDrag;
                        auto bounds = slider->getLookAndFeel()
                            .getSliderLayout(*slider).sliderBounds;
                        if (rotary)
                        {
                            const auto size = juce::jmin(bounds.getWidth(),
                                                         bounds.getHeight());
                            const int diameter = juce::jmin(size,
                                juce::roundToInt(size * 0.8f + 7.0f));
                            bounds = juce::Rectangle<int>(diameter, diameter)
                                .withCentre(bounds.getCentre());
                        }
                        add(*child, id, bounds, rotary);
                    }
                    else if (dynamic_cast<CircularTextToggle*>(child) != nullptr)
                        add(*child, id, child->getLocalBounds(), true);
                    else if (static_cast<bool>(child->getProperties().getWithDefault("sequencerBankPower", false)))
                        add(*child, id, juce::Rectangle<int>(8, 8).withCentre(child->getLocalBounds().getCentre()), true);
                    else if (static_cast<bool>(child->getProperties().getWithDefault("ledOnly",false))
                          || static_cast<bool>(child->getProperties().getWithDefault("statusLedOnly",false)))
                    {
                        const int ledSize=juce::roundToInt(static_cast<float>(child->getProperties().getWithDefault("ledDiameter",8.0f)));
                        add(*child,id,juce::Rectangle<int>(ledSize,ledSize).withCentre(child->getLocalBounds().getCentre()),true);
                    }
                    else add(*child, id, child->getLocalBounds(), false);
                    continue;
                }
                self(self, *child);
            }
        };
        scan(scan, editor.content);
        if (editor.sequencerOpen && editor.sequencerPanel != nullptr)
            editor.sequencerPanel->visitMidiTargetDials(add);
        if (next != targets)
        {
            targets = std::move(next);
            repaint();
            updateMouseCursor();
        }
    }
    bool hitTest(int, int) override
    {
        // Receive mouse moves across the whole panel so underlying controls
        // cannot show their own hand cursor outside a MIDI target.
        return true;
    }
    juce::MouseCursor getMouseCursor() override
    {
        // JUCE queries this when the mouse moves, including inside a single
        // overlay component. Use the real local outline hit test, not a cached
        // cursor state or the rectangular bounding box of a rotary.
        return juce::MouseCursor(find(getMouseXYRelative().toFloat(), false) != nullptr
            ? juce::MouseCursor::PointingHandCursor
            : juce::MouseCursor::NormalCursor);
    }
    void mouseEnter(const juce::MouseEvent&) override { updateMouseCursor(); }
    void mouseMove(const juce::MouseEvent&) override { updateMouseCursor(); }
    void mouseDrag(const juce::MouseEvent&) override { updateMouseCursor(); }
    void mouseDown(const juce::MouseEvent& event) override
    {
        const auto* target = find(event.position);
        if (target == nullptr) return;
        const auto id = target->id;
        if (event.mods.isRightButtonDown())
        {
            editor.processor.clearMidiLearn(id);
            editor.information.setText("MIDI LEARN | Assignment cleared.",
                                       juce::dontSendNotification);
        }
        else if (event.mods.isLeftButtonDown())
        {
            editor.processor.armMidiLearn(id);
            const auto* parameter = editor.processor.parameters.getParameter(id);
            if (id == "sequencerStepNudge" || id == "sequencerGateNudge")
                editor.information.setText("MIDI LEARN | Turn an absolute MIDI CC knob for "
                    + juce::String(id == "sequencerStepNudge" ? "STEPS" : "GATE") + " nudge.",
                    juce::dontSendNotification);
            else
            {
                const auto title = parameter != nullptr ? parameter->getName(64)
                    : id == "sequencerWaveformAction" ? juce::String("WAVEFORM")
                    : id == "sequencerUserWaveformAction" ? juce::String("USER") : id;
                editor.information.setText("MIDI LEARN | Move a MIDI controller for "
                    + title + ".", juce::dontSendNotification);
            }
        }
        refresh();
    }
    void paint(juce::Graphics& g) override
    {
        for (const auto& target : targets)
        {
            const auto colour = target.armed ? templateTheme::ink(*this, juce::Colour(0xffffd46a))
                                             : templateTheme::ink(*this, juce::Colour(0xff69bfff));
            g.setColour(colour.withAlpha(target.cc >= 0 || target.armed ? 1.0f : 0.7f));
            if (target.circle) g.drawEllipse(target.bounds, 1.5f);
            else g.drawRoundedRectangle(target.bounds, 2.0f, 1.3f);
            if (target.cc >= 0)
            {
                const auto badge = juce::Rectangle<float>(22.0f, 12.0f).withCentre(
                    { target.bounds.getCentreX(), target.bounds.getBottom() - 3.0f });
                g.setColour(templateTheme::ink(*this, juce::Colour(0xff316b9f)));
                g.fillRoundedRectangle(badge, 3.0f);
                g.setColour(templateTheme::ink(*this, juce::Colour(0xffa8d8ff)));
                g.drawRoundedRectangle(badge, 3.0f, 0.8f);
                g.setColour(juce::Colours::white);
                g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
                g.drawText(juce::String(target.cc), badge.toNearestInt(),
                           juce::Justification::centred, false);
            }
        }
    }
private:
    struct Target
    {
        juce::String id;
        juce::Rectangle<float> bounds;
        bool circle;
        int cc;
        bool armed;
        bool operator==(const Target& t) const
        { return id == t.id && bounds == t.bounds && circle == t.circle
            && cc == t.cc && armed == t.armed; }
    };
    const Target* find(juce::Point<float> point, bool includeBadge = true) const
    {
        for (auto it = targets.rbegin(); it != targets.rend(); ++it)
        {
            bool inside = it->bounds.contains(point);
            if (inside && it->circle)
            {
                const auto centre = it->bounds.getCentre();
                const auto dx = point.x - centre.x;
                const auto dy = point.y - centre.y;
                const auto radius = it->bounds.getWidth() * 0.5f;
                inside = dx * dx + dy * dy <= radius * radius;
            }
            if (inside || (includeBadge && it->cc >= 0
                && juce::Rectangle<float>(22.0f, 12.0f)
                    .withCentre({ it->bounds.getCentreX(),
                                  it->bounds.getBottom() - 3.0f })
                    .contains(point)))
                return &*it;
        }
        return nullptr;
    }
    VortexAudioProcessorEditor& editor;
    std::vector<Target> targets;
};

void VortexAudioProcessorEditor::setMidiLearnOpen(bool open)
{
    if (midiLearnOverlay == nullptr) return;
    midiLearnButton.setToggleState(open, juce::dontSendNotification);
    midiLearnOverlay->setVisible(open);
    if (open)
    {
        midiLearnOverlay->setBounds(content.getLocalBounds());
        midiLearnOverlay->toFront(false);
        midiLearnButton.toFront(false);
        midiLearnOverlay->refresh();
        information.setText("MIDI LEARN | Click a highlighted control, then move "
            "a MIDI CC controller. Right-click to clear.", juce::dontSendNotification);
    }
    else processor.cancelMidiLearn();
    updateMouseCursor();
}

// Dedicated Pumper graph uses the same envelope function as the audio engine.
// The editable curve is the base parameter state; the dot is the actual DSP
// phase and smoothed gain (including sequencer modulation).
class VortexAudioProcessorEditor::PumperEnvelopeGraph final : public juce::Component,
                                                              public juce::SettableTooltipClient
{
public:
    explicit PumperEnvelopeGraph(VortexAudioProcessor& p) : processor(p)
    {
        setName("Pumper Envelope");
        setTooltip("ENVELOPE | Drag the three nodes to adjust attack, hold and release. Drag the first node vertically for depth.");
    }
    ~PumperEnvelopeGraph() override { finishGesture(); }
    void paint(juce::Graphics& g) override
    {
        const auto& palette=processor.componentPalette();
        const auto area=getLocalBounds().toFloat();
        const auto plot=plotBounds();
        const auto base=readEnvelope();
        const auto live=processor.getExpansionGuide(8);
        const bool active=live.count>0;
        g.setColour(templateTheme::colour(palette,templateTheme::gridBackground));
        g.fillRoundedRectangle(area,4.0f);
        g.setColour(templateTheme::colour(palette,templateTheme::gridLine));
        g.drawRoundedRectangle(area.reduced(.5f),4.0f,1.0f);
        for(int i=0;i<=8;++i) {const float x=plot.getX()+plot.getWidth()*static_cast<float>(i)/8.0f;g.drawVerticalLine(juce::roundToInt(x),plot.getY(),plot.getBottom());}
        for(int i=0;i<=2;++i) {const float y=plot.getY()+plot.getHeight()*static_cast<float>(i)/2.0f;g.drawHorizontalLine(juce::roundToInt(y),plot.getX(),plot.getRight());}
        const auto point=[&](float phase,float gain) {return juce::Point<float>(plot.getX()+plot.getWidth()*phase,plot.getBottom()-plot.getHeight()*gain);};
        const auto pathFor=[&](const vortex::rhythm::Envelope& env)
        {
            juce::Path path;
            path.startNewSubPath(point(0.0f,1.0f));
            path.lineTo(point(env.attack,1.0f-env.depth));
            path.lineTo(point(env.attack+env.hold,1.0f-env.depth));
            for(int i=1;i<=96;++i) {
                const float t=static_cast<float>(i)/96.0f;
                path.lineTo(point(env.attack+env.hold+env.release*t,1.0f-env.depth*(1.0f-vortex::rhythm::curve(t,env.shape))));
            }
            path.lineTo(point(1.0f,1.0f));
            return path;
        };
        auto outline=pathFor(base);auto fill=outline;
        fill.lineTo(point(1.0f,0.0f));fill.lineTo(point(0.0f,0.0f));fill.closeSubPath();
        const auto accent=templateTheme::colour(palette,templateTheme::effectTop);
        g.setColour(accent.withAlpha(.24f));g.fillPath(fill);
        g.setColour(templateTheme::colour(palette,templateTheme::controls));g.strokePath(outline,juce::PathStrokeType(1.5f));
        const auto nodes=handlePoints(base);
        g.setColour(templateTheme::colour(palette,templateTheme::active));
        for(const auto& node:nodes) g.fillEllipse(node.x-3.0f,node.y-3.0f,6.0f,6.0f);
        if(active)
        {
            const vortex::rhythm::Envelope effective{live.position[2],live.position[3],live.position[4],live.position[5],live.position[6]};
            const auto effectivePath=pathFor(effective);
            g.setColour(templateTheme::colour(palette,templateTheme::sweepMarkerAlt).withAlpha(.65f));
            g.strokePath(effectivePath,juce::PathStrokeType(1.0f));
            const auto marker=point(juce::jlimit(0.0f,1.0f,live.position[1]),juce::jlimit(0.0f,1.0f,live.position[0]));
            g.drawVerticalLine(juce::roundToInt(marker.x),plot.getY(),plot.getBottom());
            g.fillEllipse(marker.x-3.5f,marker.y-3.5f,7.0f,7.0f);
        }
        g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
        g.setColour(templateTheme::colour(palette,templateTheme::text));
        g.drawText("GAIN",4,2,36,11,juce::Justification::centredLeft);
        g.drawText("CYCLE",getWidth()-40,getHeight()-12,36,10,juce::Justification::centredRight);
    }
    void mouseDown(const juce::MouseEvent& event) override
    {
        if(!event.mods.isLeftButtonDown()) return;
        finishGesture();
        const auto nodes=handlePoints(readEnvelope());
        float closest=15.0f;
        for(int i=0;i<3;++i)
        {
            const float distance=event.position.getDistanceFrom(nodes[static_cast<size_t>(i)]);
            if(distance<closest) {closest=distance;dragged=i;}
        }
        if(dragged<0) return;
        static constexpr std::array<const char*,3> ids{{"pumAttack","pumHold","pumRelease"}};
        timeParameter=processor.parameters.getParameter(ids[static_cast<size_t>(dragged)]);
        if(timeParameter!=nullptr) timeParameter->beginChangeGesture();
        if(dragged==0) {depthParameter=processor.parameters.getParameter("pumDepth");if(depthParameter!=nullptr) depthParameter->beginChangeGesture();}
    }
    void mouseDrag(const juce::MouseEvent& event) override
    {
        if(dragged<0 || timeParameter==nullptr) return;
        const auto plot=plotBounds();
        const float phase=juce::jlimit(0.0f,1.0f,(event.position.x-plot.getX())/plot.getWidth());
        const auto env=readEnvelope();
        // Preserve the other two durations. If their sum is already over one
        // cycle, the normalised display still reflects the actual DSP curve.
        const float start=dragged==0?0.0f:dragged==1?env.attack:env.attack+env.hold;
        const float wanted=juce::jlimit(0.0f,1.0f,phase-start);
        const auto raw=readValues();
        const float other=(raw[2]+raw[3]+raw[4]-raw[static_cast<size_t>(dragged+2)])*.01f;
        const float duration=(wanted+other<=1.0f)?wanted: (wanted>=.999f?1.0f:juce::jmin(1.0f,wanted*other/(1.0f-wanted)));
        timeParameter->setValueNotifyingHost(timeParameter->convertTo0to1(duration*100.0f));
        if(depthParameter!=nullptr)
        {
            const float depth=juce::jlimit(0.0f,100.0f,100.0f*(event.position.y-plot.getY())/plot.getHeight());
            depthParameter->setValueNotifyingHost(depthParameter->convertTo0to1(depth));
        }
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { finishGesture(); }
private:
    VortexAudioProcessor& processor;
    int dragged=-1;
    juce::RangedAudioParameter* timeParameter=nullptr;
    juce::RangedAudioParameter* depthParameter=nullptr;
    void finishGesture()
    {
        if(timeParameter!=nullptr) timeParameter->endChangeGesture();
        if(depthParameter!=nullptr) depthParameter->endChangeGesture();
        timeParameter=nullptr;depthParameter=nullptr;dragged=-1;
    }
    juce::Rectangle<float> plotBounds() const {return getLocalBounds().toFloat().reduced(9.0f,13.0f);}
    vortex::rhythm::Values readValues() const
    {
        vortex::rhythm::Values values{};
        const auto& def=vortex::expansion::engines[8];
        for(size_t i=0;i<values.size();++i) {
            const auto* raw=processor.parameters.getRawParameterValue(def.controls[i].id);
            values[i]=raw!=nullptr?raw->load(std::memory_order_relaxed):def.controls[i].initial;
        }
        return values;
    }
    vortex::rhythm::Envelope readEnvelope() const {return vortex::rhythm::envelope(readValues());}
    std::array<juce::Point<float>,3> handlePoints(const vortex::rhythm::Envelope& e) const
    {
        const auto plot=plotBounds();
        const auto at=[&](float x,float gain){return juce::Point<float>(plot.getX()+x*plot.getWidth(),plot.getBottom()-gain*plot.getHeight());};
        return {{at(e.attack,1.0f-e.depth),at(e.attack+e.hold,1.0f-e.depth),at(e.attack+e.hold+e.release,1.0f)}};
    }
};

VortexAudioProcessorEditor::VortexAudioProcessorEditor(VortexAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    processor.serviceComponentTheme(true);
    effectPage = processor.getInstanceEffectPage();
    const auto storedSettings = loadInterfaceSettings();
    defaultZoomPercent = storedSettings.scalePercent;
#if defined(VORTEX_HAS_BACKGROUND_PNG)
    vortexBackdrop = juce::ImageFileFormat::loadFrom(BinaryData::background_png,
        static_cast<size_t>(BinaryData::background_pngSize));
#elif defined(VORTEX_HAS_LEGACY_BACKGROUND)
    vortexBackdrop = juce::ImageFileFormat::loadFrom(BinaryData::vortex_backdrop_png,
        static_cast<size_t>(BinaryData::vortex_backdrop_pngSize));
#endif
    const auto presetsDirectory = VortexAudioProcessor::getPresetsDirectory();
    loadFavouritePresets();
    const auto storedPresetFile = processor.getCurrentPresetFile();
    const auto storedPresetFolder = storedPresetFile.getParentDirectory();
    if (storedPresetFile != juce::File()
        && (storedPresetFolder == presetsDirectory
            || storedPresetFolder.isAChildOf(presetsDirectory)))
    {
        currentPresetFile = storedPresetFile;
        selectedPresetFolder = storedPresetFolder;
    }

#if VORTEX_HAS_PNG_LOGO
    logoDrawable = juce::Drawable::createFromImageData(
        BinaryData::logo_png, static_cast<size_t>(BinaryData::logo_pngSize));
#else
    logoDrawable = juce::Drawable::createFromImageData(
        BinaryData::logo_svg, static_cast<size_t>(BinaryData::logo_svgSize));
#endif
    lookAndFeel.setThemePalette(processor.componentPalette());
    zoomMenuLookAndFeel.setThemePalette(processor.componentPalette());
    lookAndFeel.setPopupBorderColourProvider([this] { return panelAccent(1); });
    zoomMenuLookAndFeel.setPopupBorderColourProvider([this] { return panelAccent(1); });
    setLookAndFeel(&lookAndFeel);
    // Zoom uses the regular Dusk-style popup palette at a smaller font.
    zoomMenuLookAndFeel.setPopupBorderColour(panelAccent(1));
    addAndMakeVisible(content);
    content.addMouseListener(this, true);
    content.setInterceptsMouseClicks(false, true);

    versionLabel.setText("v" + juce::String(JucePlugin_VersionString),
                         juce::dontSendNotification);
    versionLabel.setJustificationType(juce::Justification::centred);
    versionLabel.setColour(juce::Label::textColourId, knobIndicatorColour);
    versionLabel.setFont(juce::Font(juce::FontOptions(8.5f,
                                                     juce::Font::bold)));
    content.addAndMakeVisible(versionLabel);

    // Wide Chorus / Doubler left column, compact Phaser / Flanger right.
    // Sequencer target IDs stay attached to their original parameters.
    static constexpr std::array<const char*, 26> effectIds
    { "chorusRate", "chorusDepth", "chorusPreDelay", "chorusVoices",
      "chorusFeedback", "chorusWidth",
      "phaserRate", "phaserDepth", "phaserStages",
      "flangerRate", "flangerDepth", "flangerFeedback",
      "doublerTightness", "doublerDetune", "doublerSpread",
      "doublerPitchRate", "doublerPitchDepth", "doublerTiming",
      "doublerVoices", "phaserCenter",
      "flangerPhase", "flangerOffset", "flangerShape", "flangerTone",
      "chorusLfoShape", "phaserLfoShape" };
    static constexpr std::array<const char*, 26> effectCaptions
    { "RATE", "DEPTH", "PRE", "VOICES", "FDBK", "WIDTH",
      "RATE", "DEPTH", "STAGES", "RATE", "DEPTH", "FDBK",
      "TIGHT", "DETUNE", "SPRD", "RATE", "DEPTH", "TIMING",
      "VOICES", "FREQ", "PHASE", "OFFSET", "WAVE", "TONE",
      "WAVE", "WAVE" };
    static constexpr std::array<const char*, 26> effectHelp
    { "Chorus modulation rate, 0.01 to 10 Hz. Mode 2 scales speed with Depth; 0.65 produces 5 Hz at 15.34 ms Depth.",
      "Chorus modulation depth, 0 to 24 ms. Mode 2 has an earlier response and increases delayed signal, centre delay, sweep (up to +/-3.75 ms) and speed.",
      "Chorus pre-delay, 0 to 50 ms. Mode 1 sets the minimum delay; Mode 2 scales the centre delay.",
      "Number of independent chorus voices, 1 to 8.",
      "Chorus feedback, 0-100%. Adds stronger, bounded regeneration.",
      "Stereo width of chorus wet signal, 0 to 200%.",
      "Phaser sweep rate.", "Phaser sweep depth.",
        "Choose 2-12 phaser poles. Changes are crossfaded to prevent clicks.",
      "Flanger sweep rate.", "Flanger delay depth.",
      "Flanger feedback, -100% to +100%; negative reverses polarity.",
      "Tightness moves the base doubling delay (with click-free crossfades).",
      "Detune amount in cents (0-36c). Voices shift up and down in pitch.",
      "Stereo separation of the eight independently placed doubled voices.",
      "Pitch sweep rate, 0-100%, about 0.1-3.6 Hz internally.",
      "Doubler pitch-sweep depth, 0-250% (up to about +/-120 cents).",
      "Extra timing offsets, 0-800 ms; long settings become audible repeats.",
      "Independent Doubler voices, 1 to 8, also available to the sequencer.",
      "Phaser centre frequency, 75 Hz-7.5 kHz. Depth controls its sweep.",
      "Flanger L/R LFO phase offset, 0-180 deg. Default: 90 deg.",
      "Flanger base delay, 0-12 ms. Higher offsets lower the comb notches.",
      "Flanger LFO wave: Sine, Tri, Saw, Ramp, Exp, Inv Exp, Random or Round Square.",
      "Flanger tone: 0% deep low-pass to 100% unfiltered.",
      "Chorus LFO wave: Sine, Tri, Saw, Ramp, Exp, Inv Exp, Random or Round Square.",
      "Phaser LFO: Sine, Tri, Saw, Ramp, Exp, Inv Exp, Random or Round Square." };
    static_assert(std::tuple_size<decltype(effectDials)>::value == effectIds.size(),
        "Effect dial array must match parameter IDs");
    static_assert(effectCaptions.size() == effectIds.size());
    static_assert(effectHelp.size() == effectIds.size());
    for (size_t i = 0; i < effectDials.size(); ++i)
    {
        effectDials[i] = addDial(effectIds[i], effectCaptions[i], effectHelp[i]);
        const juce::String caption(effectCaptions[i]);
        const auto fullName=caption=="PRE" ? juce::String("PRE DELAY") : caption=="FDBK" ? juce::String("FEEDBACK") : caption=="SPRD" ? juce::String("SPREAD") : caption=="TIGHT" ? juce::String("TIGHTNESS") : caption=="FREQ" ? juce::String("FREQUENCY") : caption;
        effectDials[i]->fullCaption=fullName;
        effectDials[i]->label.setTooltip(fullName + " | " + effectHelp[i]);
        effectDials[i]->slider.setTooltip(fullName + " | " + effectHelp[i]);
        // All effect knobs have the same label and readout font sizes.
        // Compact unit spelling avoids text overlap in narrow rows.
        effectDials[i]->slider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 54, 16);
    }
    // Chorus LFO selection uses the same full-size knob as the other FX.
    // Its eight text values fit the standard 54 px readout without shrinking.
    // RATE continues to provide the 0.01 to 10 Hz LFO speed control.
    // All seven Phaser knobs remain visible at their original size.
    static constexpr std::array<const char*, 2> phaserExtraIds
        { "phaserFeedback", "phaserStereo" };
    static constexpr std::array<const char*, 2> phaserExtraLabels
        { "FDBK", "SPRD" };
    static constexpr std::array<const char*, 2> phaserExtraHelp
        { "Phaser feedback, -90% to +90%. Negative reverses polarity.",
          "Phaser L/R phase difference, 0-180 deg. The left LFO stays fixed." };
    for (size_t i = 0; i < phaserDetailDials.size(); ++i)
    {
        phaserDetailDials[i] = addDial(
            phaserExtraIds[i], phaserExtraLabels[i], phaserExtraHelp[i]);
        const juce::String fullName(i==0 ? "FEEDBACK" : "SPREAD");
        phaserDetailDials[i]->fullCaption=fullName;
        phaserDetailDials[i]->label.setTooltip(fullName + " | " + phaserExtraHelp[i]);
        phaserDetailDials[i]->slider.setTooltip(fullName + " | " + phaserExtraHelp[i]);
        phaserDetailDials[i]->slider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 54, 16);
    }
    static constexpr std::array<const char*, 4> enableIds {
        "chorusEnabled", "phaserEnabled", "flangerEnabled", "doublerEnabled" };
    static constexpr std::array<const char*, 4> enableNames {
        "Chorus", "Phaser", "Flanger", "Doubler" };
    for (size_t i = 0; i < effectEnabledButtons.size(); ++i)
    {
        auto& button = effectEnabledButtons[i];
        button.setName(juce::String(enableNames[i]) + " On/Off");
        button.getProperties().set("midiLearnId", juce::String(enableIds[i]));
        button.getProperties().set("envDragId", juce::String(enableIds[i]));
        button.setButtonText({});
        button.setClickingTogglesState(true);
        button.getProperties().set("statusLedOnly", true);
        button.getProperties().set("activeColour", juce::Colour(0xffffb64e).toString());
        button.setTooltip("Switch the " + juce::String(enableNames[i])
            + " effect on or off (smooth dry transition).");
        content.addAndMakeVisible(button);
        effectEnabledAttachments[i] = std::make_unique<ButtonAttachment>(
            processor.parameters, enableIds[i], button);
    }
    // Two numbered LEDs use Afterglow's Multi-Tap rendering. A single
    // choice parameter owns the pair, so there is always exactly one selection.
    for (size_t mode = 0; mode < chorusModeButtons.size(); ++mode)
    {
        auto& button = chorusModeButtons[mode];
        const auto number = juce::String(static_cast<int>(mode) + 1);
        button.setButtonText(number);
        button.getProperties().set("statusLedOnly", true);
        button.getProperties().set("ledDiameter", 12.0f);
        button.getProperties().set("activeColour", controlAccentColour.toString());
        button.getProperties().set("midiLearnId", "chorusMode");
        button.getProperties().set("envDragId", "chorusMode");
        button.setClickingTogglesState(false);
        button.setName("Chorus " + number);
        button.setTooltip(mode == 0 ? "Original multi-voice chorus."
                                    : "Reference-matched short-delay stereo chorus. Depth sets effect strength, sweep and speed.");
        content.addAndMakeVisible(button);
        button.onClick = [this, mode]
        {
            if (chorusModeAttachment != nullptr)
                chorusModeAttachment->setValueAsCompleteGesture(static_cast<float>(mode));
        };
    }
    if (auto* parameter = processor.parameters.getParameter("chorusMode"))
    {
        chorusModeAttachment = std::make_unique<juce::ParameterAttachment>(
            *parameter, [this](float value)
            {
                const int mode = juce::jlimit(0, 1, juce::roundToInt(value));
                for (size_t i = 0; i < chorusModeButtons.size(); ++i)
                    chorusModeButtons[i].setToggleState(static_cast<int>(i) == mode,
                                                        juce::dontSendNotification);
            });
        chorusModeAttachment->sendInitialUpdate();
    }
    static constexpr std::array<const char*, 4> guideNames {
        "Chorus Guide", "Phaser Guide", "Doubler Guide", "Flanger Guide" };
    static constexpr std::array<const char*, 4> guideHelp {
        "Grey: 0-115 ms; red: actual delay sweep span, not intensity; one dot per active Chorus voice (L/R average). Mode 2 uses a shorter sweep.",
        "Grey: 25-12000 Hz (log); red: frequency span; dots: current L/R sweeps.",
        "Grey: 0-1350 ms (log); red: delay span; dots: current outermost voices.",
        "Grey: 0-18 ms; red: delay span; dots: current left/right taps." };
    for (size_t i = 0; i < sweepGuideHotspots.size(); ++i)
    {
        auto& guide = sweepGuideHotspots[i];
        guide.setName(guideNames[i]);
        guide.setTooltip(guideHelp[i]);
        guide.setColour(juce::Label::backgroundColourId,
                        juce::Colours::transparentBlack);
        guide.setColour(juce::Label::outlineColourId,
                        juce::Colours::transparentBlack);
        guide.setInterceptsMouseClicks(true, false);
        content.addAndMakeVisible(guide);
    }
    for (size_t e=0; e<expansionDials.size(); ++e)
    {
        const auto& engine = vortex::expansion::engines[e];
        for (size_t c=0; c<engine.controls.size(); ++c)
        {
            const auto& control=engine.controls[c];
            auto* dial=addDial(control.id, control.caption, control.help);
            dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 16);
            const auto fullName=juce::String(control.name).fromFirstOccurrenceOf(juce::String(engine.name) + " ", false, false).toUpperCase();
            const auto tooltip=fullName + " | " + control.help;
            dial->fullCaption=fullName;
            // Match the fixed 10.5 px readout font; strip unnecessary trailing decimal zeroes.
            const int decimals=control.step>=1.0f?0:control.step>=0.1f?1:2;
            // Choice parameters retain JUCE's exact named value conversion,
            // including typed entry, while numeric knobs use compact decimals.
            if (!vortex::expansion::isWaveControl(static_cast<int>(e), static_cast<int>(c))
                && !vortex::expansion::isRhythmRate(static_cast<int>(e),static_cast<int>(c)))
                dial->slider.textFromValueFunction=[decimals](double value)
                {
                    auto text=juce::String(value, decimals);
                    if (decimals>0) text=text.trimCharactersAtEnd("0").trimCharactersAtEnd(".");
                    return text;
                };
            if(e==7 && c==2)
            {
                dial->slider.textFromValueFunction=[](double value) {return value<0.5?juce::String("Freeze"):juce::String(juce::roundToInt(value));};
                dial->slider.valueFromTextFunction=[](const juce::String& text) {return text.trim().equalsIgnoreCase("Freeze")?0.0:text.getDoubleValue();};
            }
            dial->label.setTooltip(tooltip);
            dial->slider.setTooltip(tooltip);
            if(c==engine.controls.size()-1)
            {
                static constexpr std::array<const char*,9> mixCaptions {{"ENS","ROT","TREM","PAN","VIB","DIM","RING","STUT","PUMP"}};
                dial->label.setText(mixCaptions[e],juce::dontSendNotification);
                dial->fullCaption=juce::String(engine.name).toUpperCase()+" LEVEL";
                const auto levelHelp=dial->fullCaption+" | "+control.help;
                dial->label.setTooltip(levelHelp);
                dial->slider.setTooltip(levelHelp);
                dial->label.setUnassignedColour(effectHeaderColours[e%4]);
                dial->slider.setDoubleClickReturnValue(true,100.0);
            }
            expansionDials[e][c]=dial;
        }
        auto& button=expansionPower[e];
        button.setName(engine.powerName);
        button.setButtonText({});
        button.setClickingTogglesState(true);
        button.getProperties().set("statusLedOnly", true);
        button.getProperties().set("activeColour", juce::Colour(0xffffb64e).toString());
        button.getProperties().set("midiLearnId", juce::String(engine.powerId));
        button.getProperties().set("envDragId", juce::String(engine.powerId));
        button.setTooltip("Switch " + juce::String(engine.name) + " modulation on or off.");
        content.addAndMakeVisible(button);
        expansionPowerAttachments[e]=std::make_unique<ButtonAttachment>(processor.parameters, engine.powerId, button);
        static constexpr std::array<const char*,9> expansionGuideHelp {{
            "Delay range (0-130 ms), with a marker for each active ensemble voice.",
            "Current bass and treble rotor positions and modulation range.",
            "Left and right full-band or treble gain and modulation range.",
            "Actual pan positions of the two stereo sources.",
            "Left and right pitch-delay positions on a 0-40 ms scale.",
            "Four complementary delay positions on a 0-80 ms scale.",
            "Current bipolar modulation gain for each channel.",
            "Current slice playback position and repeat activity.",
            "Current envelope gain and range. The graph shows the full cycle."
        }};
        auto& guide=expansionGuideHotspots[e];
        guide.setName(juce::String(engine.name) + " Guide");
        guide.setTooltip(expansionGuideHelp[e]);
        guide.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        guide.setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
        guide.setInterceptsMouseClicks(true,false);
        content.addAndMakeVisible(guide);
    }
    pumperGraph=std::make_unique<PumperEnvelopeGraph>(processor);
    content.addAndMakeVisible(*pumperGraph);
    effectPageHeading.setText("FX", juce::dontSendNotification);
    dca::compactRadio::configureHeading(effectPageHeading);
    effectPageHeading.setJustificationType(juce::Justification::centred);
    effectPageHeading.setTooltip("FX | Select the visible effect page. All enabled effects remain active.");
    content.addAndMakeVisible(effectPageHeading);
    for (size_t i=0; i<effectPageButtons.size(); ++i)
    {
        auto& button=effectPageButtons[i];
        const int page=static_cast<int>(i);
        const auto number=juce::String(page+1);
        button.setName("FX Page " + number);
        button.setButtonText(number);
        dca::compactRadio::configure(button);
        button.setClickingTogglesState(false);
        button.setEnabled(page<effectPageCount);
        button.setToggleState(page==effectPage,juce::dontSendNotification);
        button.setTooltip(page<effectPageCount ? "FX | Show effect page " + number + ". All enabled effects remain active."
                                             : juce::String("FX | Reserved for future effect engines."));
        button.onClick=[this,page] { setEffectPage(page); };
        content.addAndMakeVisible(button);
    }
    mixDial = addDial("mix", "MIX",
        "Blend the dry sound with the enabled effects in parallel.");
    mixDial->slider.setCentreDetent(50.0);
    mixDial->slider.setDoubleClickReturnValue(true, 50.0);
    mixDial->slider.textFromValueFunction = [](double value)
    {
        const double signedValue = 2.0 * value - 100.0;
        return juce::String(signedValue, 1) + "%";
    };
    mixDial->slider.valueFromTextFunction = [](const juce::String& text)
    { return juce::jlimit(0.0, 100.0, 50.0 + 0.5 * static_cast<double>(text.getFloatValue())); };
    mixDial->slider.updateText();
    outputDial = addDial("output", "OUT",
        "Adjust final output level. 0 dB has a centre detent.");
    outputDial->slider.setDoubleClickReturnValue(true, 0.0);
    // Central mixer reuses the existing level parameters and attachments.
    static constexpr std::array<const char*, 4> levelIds {
        "chorusLevel", "phaserLevel", "doublerLevel", "flangerLevel" };
    static constexpr std::array<const char*, 4> levelNames {
        "CHORUS", "PHASER", "DOUBLER", "FLANGER" };
    static constexpr std::array<const char*, 4> levelCaptions {
        "CHOR", "PHAS", "DOUB", "FLNG" };
    for (size_t i = 0; i < effectLevelDials.size(); ++i)
    {
        const auto description = juce::String("Independent wet level, 0-200% (100% = unity). Master MIX is unchanged.");
        auto* dial = addDial(levelIds[i], levelCaptions[i], description.toRawUTF8());
        effectLevelDials[i] = dial;
        dial->fullCaption=juce::String(levelNames[i])+" LEVEL";
        dial->label.setUnassignedColour(effectHeaderColours[i]);
        dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 16);
        dial->slider.setDoubleClickReturnValue(true, 100.0);
        const auto tooltip=dial->fullCaption+" | "+description;
        dial->label.setTooltip(tooltip);
        dial->slider.setTooltip(tooltip);
    }
    createLevelPins();
    themeDial = addDial("", "THEME",
        "Fade between background artwork and the selected colour gradient.", false);
    themeDial->label.setJustificationType(juce::Justification::centred);
    themeDial->slider.setRange(0.0, 100.0, 0.0);
    themeDial->slider.setValue(processor.componentPalette().themePercent.value_or(50.0),
                               juce::dontSendNotification);
    themeDial->slider.setDoubleClickReturnValue(true, 50.0);
    themeDial->slider.onInitReset = [this] { themeDial->slider.setValue(50.0, juce::sendNotificationSync); };
    themeDial->slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    themeDial->slider.getProperties().set("afterglowTopBarKnob", true);
    themeDial->slider.onValueChange = [this]
    {
        auto& theme = processor.componentPalette();
        const bool pendingExternalRefresh = observedThemeRevision != processor.componentThemeRevision();
        const auto value = themeDial->slider.getValue();
        if (theme.themePercent != value)
        {
            theme.themePercent = value;
            processor.componentThemeChanged();
        }
        if (pendingExternalRefresh)
        {
            refreshComponentTheme();
            if (componentThemeEditor != nullptr) componentThemeEditor->refresh(true);
        }
        else
            observedThemeRevision = processor.componentThemeRevision();
        information.setText(
            "THEME | Fade from artwork to the selected theme gradient.",
            juce::dontSendNotification);
        repaint();
        if (sequencerPanel != nullptr) sequencerPanel->repaint();
    };

    componentThemeEditor = std::make_unique<templateTheme::ComponentThemeEditor>(*this,
        processor.componentPalette(), processor.componentThemeFile(), processor.componentThemeSettings(),
        [this] { processor.componentThemeChanged(); refreshComponentTheme(); },
        [this](const juce::String& message) { information.setText(message, juce::dontSendNotification); },
        [this](bool visible) { componentThemeButton.setToggleState(visible, juce::dontSendNotification); });
    componentThemeButton.setName("Theme Editor");
    componentThemeButton.setTooltip("Customise and share the component colour palette");
    componentThemeButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    componentThemeButton.getProperties().set("themeGearIcon", true);
    componentThemeButton.getProperties().set("yellowActive", true);
    componentThemeButton.getProperties().set("activeColour", presetAccentColour.toString());
    componentThemeButton.setClickingTogglesState(false);
    componentThemeButton.onClick = [this] { componentThemeEditor->show(!componentThemeEditor->isVisible()); };
    content.addAndMakeVisible(componentThemeButton);

    logoHotspot.setName("Vortex Logo / Zoom");
    logoHotspot.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    logoHotspot.onClick = [this] { showZoomMenu(); };
    content.addAndMakeVisible(logoHotspot);

    browserMixDial = addDial(
        "mix", "MIX",
        "Browser copy of the main Mix control. It changes the same Mix level without becoming a sequencer target.");
    browserMixDial->parameterId.clear();
    browserMixDial->slider.onSavedStateReset = [this]
    {
        const auto saved = processor.getSavedParameterValue("mix");
        if (! saved.has_value()) return false;
        browserMixDial->slider.setValue(*saved, juce::sendNotificationSync);
        return true;
    };
    browserMixDial->label.parameterIdProvider = {};
    browserMixDial->label.setInterceptsMouseClicks(true, false);
    browserMixDial->label.setTooltip("Browser copy of the main Mix control");
    browserMixDial->slider.setTextBoxStyle(
        juce::Slider::NoTextBox, false, 0, 0);
    browserMixDial->slider.getProperties().set("afterglowTopBarKnob", true);
    browserMixDial->slider.setCentreDetent(50.0);
    browserMixDial->slider.setDoubleClickReturnValue(true, 50.0);
    browserMixDial->slider.textFromValueFunction = [](double value)
    {
        const double signedValue = 2.0 * value - 100.0;
        return juce::String(signedValue, 1) + "%";
    };
    browserMixDial->slider.valueFromTextFunction = [](const juce::String& text)
    { return juce::jlimit(0.0, 100.0, 50.0 + 0.5 * static_cast<double>(text.getFloatValue())); };
    browserMixDial->slider.updateText();
    browserMixDial->slider.setTooltip(
        "Adjust Mix while the preset browser is open");
    browserMixDial->slider.setVisible(false);
    browserMixDial->label.setVisible(false);

    const auto trackLockedMix = [this](Dial& dial)
    {
        const auto existing = dial.slider.onValueChange;
        dial.slider.onValueChange = [this, &dial, existing]
        {
            if (existing != nullptr)
                existing();
            if (mixLockButton.getToggleState() && ! restoringLockedMix)
                lockedMixValue = dial.slider.getValue();
        };
    };
    trackLockedMix(*mixDial);
    trackLockedMix(*browserMixDial);
    mixLockButton.setClickingTogglesState(true);
    mixLockButton.setName("Mix Lock");
    mixLockButton.getProperties().set("mixLockIcon", true);
    mixLockButton.getProperties().set(
        "activeColour", knobIndicatorColour.toString());
    mixLockButton.setTooltip(
        "Lock the current Mix level so loading presets cannot change it");
    mixLockButton.onClick = [this]
    {
        if (mixLockButton.getToggleState() && mixDial != nullptr)
            lockedMixValue = mixDial->slider.getValue();
        information.setText(
            mixLockButton.getToggleState()
                ? "MIX LOCK: ON | Presets retain the current Mix level."
                : "MIX LOCK: OFF | Presets can load their saved Mix level.",
            juce::dontSendNotification);
    };
    content.addAndMakeVisible(mixLockButton);

    bypassButton.setName("Power");
    bypassButton.getProperties().set("midiLearnId", "bypass");
    bypassButton.setTooltip("Switch Vortex processing on or off");
    bypassButton.getProperties().set("ledOnly", true);
    bypassButton.getProperties().set("ledDiameter", 24.0f);
    bypassButton.getProperties().set(
        "activeColour", powerLedColour.toString());
    content.addAndMakeVisible(bypassButton);
    if (auto* parameter = processor.parameters.getParameter("bypass"))
        bypassAttachment = std::make_unique<juce::ParameterAttachment>(
            *parameter,
            [this](float value)
            {
                bypassButton.setToggleState(
                    value < 0.5f, juce::dontSendNotification);
            });
    bypassButton.onClick = [this]
    {
        // The host parameter is Bypass, while the UI presents Power.
        if (auto* parameter = processor.parameters.getParameter("bypass"))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(
                bypassButton.getToggleState() ? 0.0f : 1.0f);
            parameter->endChangeGesture();
        }
    };
    if (bypassAttachment != nullptr)
        bypassAttachment->sendInitialUpdate();

    presetBrowserButton.setName("Preset Browser");
    presetBrowserButton.setTooltip("Open or close the preset browser");
    presetBrowserButton.getProperties().set("listIcon", true);
    presetBrowserButton.getProperties().set("yellowActive", true);
    presetBrowserButton.getProperties().set(
        "activeColour", knobIndicatorColour.toString());
    presetBrowserButton.setClickingTogglesState(true);
    presetBrowserButton.onClick = [this]
    {
        setPresetBrowserOpen(presetBrowserButton.getToggleState());
    };
    content.addAndMakeVisible(presetBrowserButton);

    const auto configurePresetStepButton = [this](
        juce::ToggleButton& button, int direction,
        const juce::String& description)
    {
        button.setName(description);
        button.setTooltip(description);
        button.getProperties().set("presetArrowDirection", direction);
        button.setClickingTogglesState(false);
        content.addAndMakeVisible(button);
    };
    configurePresetStepButton(previousPresetButton, -1, "Previous preset");
    configurePresetStepButton(nextPresetButton, 1, "Next preset");
    previousPresetButton.onClick = [this] { stepPreset(-1); };
    nextPresetButton.onClick = [this] { stepPreset(1); };

    currentPresetLabel.setJustificationType(juce::Justification::centred);
    currentPresetLabel.setColour(juce::Label::backgroundColourId,
                                 juce::Colour(0xff14181d));
    currentPresetLabel.setColour(juce::Label::outlineColourId,
                                 knobTrackColour);
    currentPresetLabel.setColour(juce::Label::textColourId,
                                 knobValueColour);
    currentPresetLabel.setFont(juce::Font(
        juce::FontOptions(10.0f, juce::Font::bold)));
    currentPresetLabel.setMinimumHorizontalScale(0.68f);
    currentPresetLabel.setInterceptsMouseClicks(true, false);
    currentPresetLabel.setName("Current Preset");
    currentPresetLabel.onStep = [this](int direction) { stepPreset(direction); };
    currentPresetLabel.onShowMenu = [this] { showPresetQuickMenu(); };
    content.addAndMakeVisible(currentPresetLabel);

    const auto configureBrowserHeading = [this](
        juce::Label& label, const juce::String& text)
    {
        label.setText(text, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centredLeft);
        label.setColour(juce::Label::textColourId, knobLabelColour);
        label.setFont(juce::Font(juce::FontOptions(
            9.5f, juce::Font::bold)));
        content.addChildComponent(label);
    };
    configureBrowserHeading(presetFolderLabel, "FOLDERS");
    configureBrowserHeading(presetListLabel, "PRESETS");
    presetFolderTree.setRootItemVisible(false);
    presetFolderTree.setDefaultOpenness(false);
    presetFolderTree.setIndentSize(14);
    presetFolderTree.setColour(juce::TreeView::backgroundColourId,
                               juce::Colour(0xff11151a));
    presetFolderTree.setColour(juce::TreeView::linesColourId,
                               knobTrackColour);
    presetFolderTree.setColour(
        juce::TreeView::selectedItemBackgroundColourId,
        juce::Colours::transparentBlack);
    content.addChildComponent(presetFolderTree);
    presetList.setRowHeight(22);
    presetList.setColour(juce::ListBox::backgroundColourId,
                         juce::Colour(0xff11151a));
    presetList.setColour(juce::ListBox::outlineColourId, knobTrackColour);
    presetList.setOutlineThickness(1);
    presetList.onHorizontalStep = [this](int direction)
    {
        return handlePresetCursorKey(direction);
    };
    content.addChildComponent(presetList);

    const auto configureBrowserActionButton = [this](
        juce::ToggleButton& button, const juce::String& name,
        const juce::Identifier& icon)
    {
        button.setName(name);
        button.setTooltip(name);
        button.getProperties().set(icon, true);
        button.getProperties().set(
            "activeColour", presetAccentColour.toString());
        button.setClickingTogglesState(false);
        content.addChildComponent(button);
    };
    configureBrowserActionButton(
        presetSaveButton, "Save preset", juce::Identifier("saveIcon"));
    configureBrowserActionButton(
        presetSaveAsButton, "Save preset as", juce::Identifier("saveAsIcon"));
    configureBrowserActionButton(
        presetOpenFolderButton, "Open current preset folder",
        juce::Identifier("folderIcon"));
    presetSaveButton.onClick = [this] { saveCurrentPreset(); };
    presetSaveAsButton.onClick = [this] { showPresetSaveAs(); };
    presetOpenFolderButton.onClick = [this]
    {
        const auto root = VortexAudioProcessor::getPresetsDirectory();
        auto folder = selectedPresetFolder;
        if (! folder.isDirectory()
            || (folder != root && ! folder.isAChildOf(root)))
            folder = root;
        if (! folder.startAsProcess())
            information.setText(
                "PRESET FOLDER | The current folder could not be opened.",
                juce::dontSendNotification);
    };

    randomButton.setClickingTogglesState(false);
    midiLearnButton.setName("MIDI LEARN");
    midiLearnButton.setTooltip("Click a highlighted control, then move a MIDI "
        "CC controller; right-click to clear its assignment.");
    midiLearnButton.setClickingTogglesState(true);
    midiLearnButton.getProperties().set("midiLearnIcon", true);
    midiLearnButton.getProperties().set("yellowActive", true);
    midiLearnButton.getProperties().set("activeColour", knobIndicatorColour.toString());
    midiLearnButton.onClick = [this]
    { setMidiLearnOpen(midiLearnButton.getToggleState()); };
    content.addAndMakeVisible(midiLearnButton);

    randomButton.setName("Randomise");
    randomButton.getProperties().set("randomIcon", true);
    randomButton.getProperties().set(
        "activeColour", knobIndicatorColour.toString());
    randomButton.setTooltip(
        "Randomise the effects on the current page; preserve the sequencer, Mix and Power");
    randomButton.onClick = [this] { randomiseEffectParameters(); };
    content.addAndMakeVisible(randomButton);

    information.setText(
        "VORTEX v" + juce::String(JucePlugin_VersionString) + " | 13 modulation engines\nSelect an FX page beside the logo; all enabled engines remain active.",
        juce::dontSendNotification);
    information.setColour(juce::Label::textColourId,
                          juce::Colours::lightgrey);
    information.setJustificationType(juce::Justification::centredLeft);
    information.setFont(juce::FontOptions(11.5f));
    information.setMinimumHorizontalScale(1.0f);
    content.addAndMakeVisible(information);

    int lowerPanelState = processor.getEditorLowerPanelState();
    if (lowerPanelState < 0)
        lowerPanelState = storedSettings.sequencerOpen ? 1 : 0;
    sequencerOpen = (lowerPanelState & 1) != 0;
    envelopeViewSelected = (lowerPanelState & 2) != 0;
    selectedSequencerBank = lowerPanelState >> 2;
    processor.setEditorLowerPanelState(lowerPanelState);
    for (int bank = 0; bank < vortex::sequencer::bankCount; ++bank)
    {
        auto& panel = sequencerPanels[static_cast<size_t>(bank)];
        panel = std::make_unique<SequencerPanel>(
            processor, lookAndFeel,
            [this](juce::Graphics& g, juce::Rectangle<float> area)
            {
                paintPanelSurround(g, area, static_cast<float>(collapsedDesignHeight));
            },
            [this](const juce::String& helpText)
            {
                information.setText(helpText, juce::dontSendNotification);
            },
            [this] { return colourBarColour(); }, bank);
        content.addChildComponent(*panel);
        panel->setAnimate(storedSettings.sequencerAnimate);
        panel->setEnvView(envelopeViewSelected);
        panel->onEnvViewChanged=[this](bool enabled)
        {
            envelopeViewSelected = enabled;
            for(auto& other:sequencerPanels) if(other) other->setEnvView(enabled);
            storeLowerPanelState();
            updateSequencerTargetHighlights();
        };

        panel->onBankSelected = [this](int choice)
        {
            if (sequencerPanel == sequencerPanels[static_cast<size_t>(choice)].get()) return;
            if (sequencerPanel != nullptr) sequencerPanel->setVisible(false);
            selectedSequencerBank = choice;
            sequencerPanel = sequencerPanels[static_cast<size_t>(choice)].get();
            storeLowerPanelState();
            sequencerPanel->setVisible(sequencerOpen);
            sequencerPanel->timerTick();
            updateSequencerTargetHighlights();
            updateAnimatedParameterDisplays();
        };
        panel->onAnimateChanged = [this]
        {
            if (sequencerPanel == nullptr) return;
            for (auto& other : sequencerPanels) if (other != nullptr) other->setAnimate(sequencerPanel->getAnimate());
            updateAnimatedParameterDisplays();
            saveInterfaceSettings();
        };
    }
    sequencerPanel = sequencerPanels[static_cast<size_t>(selectedSequencerBank)].get();
    sequencerPanel->setVisible(sequencerOpen);

    sequencerButton.setClickingTogglesState(true);
    sequencerButton.setName("Sequencer");
    sequencerButton.setToggleState(sequencerOpen,
                                   juce::dontSendNotification);
    sequencerButton.getProperties().set("standardTextButton", true);
    sequencerButton.getProperties().set("yellowActive", true);
    sequencerButton.getProperties().set(
        "activeColour", knobIndicatorColour.toString());
    sequencerButton.setTooltip("Show or hide the sequencer");
    sequencerButton.onClick = [this]
    {
        setSequencerOpen(sequencerButton.getToggleState());
    };
    content.addAndMakeVisible(sequencerButton);
    sequencerButton.getProperties().set("hasSequencerPower", true);
    sequencerPowerButton.setName("Sequencer Master On");
    sequencerPowerButton.setTooltip("Enable or disable all three modulation sequencers");
    sequencerPowerButton.setClickingTogglesState(true);
    sequencerPowerButton.getProperties().set("midiLearnId", "sequencerMasterEnabled");
    sequencerPowerButton.getProperties().set("statusLedOnly", true);
    sequencerPowerButton.getProperties().set("activeColour", powerLedColour.toString());
    sequencerButton.addAndMakeVisible(sequencerPowerButton);
    sequencerPowerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.parameters, "sequencerMasterEnabled", sequencerPowerButton);
    sequencerPowerButton.getProperties().set("ledDiameter", 8.0f);

    midiLearnOverlay = std::make_unique<MidiLearnOverlay>(*this);
    content.addChildComponent(*midiLearnOverlay);
    midiLearnOverlay->setVisible(false);
    updateSequencerTargetHighlights();
    updateEffectBypassAppearance();
    updatePresetNavigationDisplay();
    updatePresetBrowserVisibility();
    refreshComponentTheme();
    setResizable(true, true);
    setResizeLimits(695, juce::roundToInt(activeDesignHeight() * 0.75f),
                    2778, activeDesignHeight() * 3);
    if (auto* editorConstrainer = getConstrainer())
        editorConstrainer->setFixedAspectRatio(
            static_cast<double>(designWidth)
                / static_cast<double>(activeDesignHeight()));
    int loadedZoom = processor.getInstanceZoom();
    if (loadedZoom < 75 || loadedZoom > 300)
        loadedZoom = defaultZoomPercent;
    const float scale = static_cast<float>(loadedZoom) * 0.01f;
    setSize(juce::roundToInt(static_cast<float>(designWidth) * scale),
            juce::roundToInt(static_cast<float>(activeDesignHeight()) * scale));
    processor.setInstanceZoom(loadedZoom);
    lastInstanceZoomSeen = loadedZoom;
    observedEditorWidth = getWidth();
    saveInterfaceSettings();
    // Use vblank updates instead of JUCE's global TimerThread.
    guiVBlank = std::make_unique<juce::VBlankAttachment>(
        this, [this](double frameTimeSeconds)
        {
            if (lastGuiFrameTime < 0.0
                || frameTimeSeconds - lastGuiFrameTime >= 0.030)
            {
                lastGuiFrameTime = frameTimeSeconds;
                updateGuiTick();
            }
        });
}

VortexAudioProcessorEditor::~VortexAudioProcessorEditor()
{
    closingEditor = true;
    guiVBlank.reset();
    processor.flushComponentTheme();
    componentThemeEditor.reset();
    juce::PopupMenu::dismissAllActiveMenus();
    presetFileChooser.reset();
    if (presetOverwriteWindow != nullptr)
    {
        presetOverwriteWindow->exitModalState(0);
        presetOverwriteWindow->setLookAndFeel(nullptr);
        presetOverwriteWindow.reset();
    }
    if (presetDeleteWindow != nullptr)
    {
        presetDeleteWindow->exitModalState(0);
        presetDeleteWindow->setLookAndFeel(nullptr);
        presetDeleteWindow.reset();
    }
    processor.cancelMidiLearn();
    midiLearnOverlay.reset();
    saveInterfaceSettings();
    if (presetFolderNameWindow != nullptr)
    {
        presetFolderNameWindow->exitModalState(0);
        presetFolderNameWindow->setLookAndFeel(nullptr);
        presetFolderNameWindow.reset();
    }
    content.removeMouseListener(this);
    presetFolderTree.setRootItem(nullptr);
    presetFolderRoot.reset();
    sequencerPanel = nullptr;
    for (auto& panel : sequencerPanels) panel.reset();
    setLookAndFeel(nullptr);
}

bool VortexAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    if (key.getKeyCode() == juce::KeyPress::leftKey)
        return handlePresetCursorKey(-1);
    if (key.getKeyCode() == juce::KeyPress::rightKey)
        return handlePresetCursorKey(1);
    return juce::AudioProcessorEditor::keyPressed(key);
}

void VortexAudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
    if (! presetBrowserOpen || ! event.mods.isPopupMenu())
        return;
    for (auto* component = event.eventComponent; component != nullptr;
         component = component->getParentComponent())
    {
        if (component != &presetList)
            continue;
        const auto relative = event.getEventRelativeTo(&presetList);
        const int row = presetList.getRowContainingPosition(
            juce::roundToInt(relative.position.x),
            juce::roundToInt(relative.position.y));
        if (row < 0)
            showPresetContextMenu({}, event.getScreenPosition());
        return;
    }
}

void VortexAudioProcessorEditor::mouseDrag(const juce::MouseEvent& event)
{
    // The existing editor listener observes child controls. Start the same
    // target-list drag as a parameter heading, without changing a normal click.
    if (!event.mods.isLeftButtonDown() || event.getDistanceFromDragStart() < 4
        || !sequencerOpen || isDragAndDropActive()
        || (midiLearnOverlay != nullptr && midiLearnOverlay->isVisible()))
        return;

    const auto* source = event.eventComponent;
    juce::String parameterId;
    if (source == &bypassButton) parameterId = "bypass";
    else if (source != nullptr) parameterId=source->getProperties().getWithDefault("envDragId",juce::var()).toString();
    if (vortex::sequencer::targetChoiceForParameter(parameterId) <= 0)
        return;

    startDragging(juce::var(juce::String(sequencerTargetDragPrefix) + parameterId),
                  event.eventComponent);
}

void VortexAudioProcessorEditor::mouseEnter(const juce::MouseEvent& event)
{
    const auto isWithin = [](juce::Component* component,
                             const juce::Component& owner)
    {
        for (auto* current = component; current != nullptr;
             current = current->getParentComponent())
            if (current == &owner)
                return true;
        return false;
    };
    for (const auto& dial : dials)
        if (isWithin(event.eventComponent, dial->slider)
            || isWithin(event.eventComponent, dial->label))
        {
            information.setText(
                (dial->fullCaption.isNotEmpty() ? dial->fullCaption + " | " : dial->label.getText() + "\n") + dial->help,
                juce::dontSendNotification);
            return;
        }
    if (sequencerPanel != nullptr
        && isWithin(event.eventComponent, *sequencerPanel))
        return;
    for (auto* component = event.eventComponent;
         component != nullptr && component != &content;
         component = component->getParentComponent())
        if (auto* tooltip = dynamic_cast<juce::TooltipClient*>(component))
            if (tooltip->getTooltip().isNotEmpty())
            {
                auto title = component->getName().trim();
                if (title.isEmpty())
                    title = "Vortex";
                information.setText(
                    title.toUpperCase() + "\n" + tooltip->getTooltip(),
                    juce::dontSendNotification);
                return;
            }
}

VortexAudioProcessorEditor::Dial* VortexAudioProcessorEditor::addDial(
    const char* id, const char* caption, const char* description,
    bool attachToParameter)
{
    auto dial = std::make_unique<Dial>();
    dial->help = description;
    dial->parameterId = attachToParameter ? juce::String(id)
                                          : juce::String();
    // Set the font property before JUCE constructs the value textbox.
    dial->slider.getProperties().set("mainDialValue", true);
    dial->targetChoice = vortex::sequencer::targetChoiceForParameter(dial->parameterId);
    dial->slider.setSliderStyle(
        juce::Slider::RotaryHorizontalVerticalDrag);
    dial->slider.setTextBoxStyle(
        juce::Slider::TextBoxBelow, false, 72, 18);
    dial->slider.setMouseDragSensitivity(80);
    dial->slider.setColour(
        juce::Slider::rotarySliderFillColourId, knobIndicatorColour);
    dial->slider.setColour(
        juce::Slider::textBoxTextColourId, knobValueColour);
    dial->slider.setColour(juce::Slider::textBoxBackgroundColourId,
                           juce::Colours::transparentBlack);
    dial->slider.setColour(juce::Slider::textBoxOutlineColourId,
                           juce::Colours::transparentBlack);
    dial->label.setText(caption, juce::dontSendNotification);
    auto* pointer = dial.get();
    dial->label.parameterIdProvider = [pointer]
    {
        return pointer->parameterId;
    };
    dial->label.setTooltip(
        "Drag " + juce::String(caption) + " onto a sequencer target slot");
    dial->label.setJustificationType(juce::Justification::centredTop);
    dial->label.setInterceptsMouseClicks(true, false);
    dial->label.setColour(juce::Label::textColourId, knobLabelColour);
    dial->label.setFont(juce::Font(juce::FontOptions(
        10.5f, juce::Font::bold)));
    content.addAndMakeVisible(dial->slider);
    content.addAndMakeVisible(dial->label);
    if (attachToParameter)
    {
        dial->slider.getProperties().set("midiLearnId", juce::String(id));
        dial->attachment = std::make_unique<SliderAttachment>(
            processor.parameters, id, dial->slider);
        if (auto* parameter = processor.parameters.getParameter(id))
            dial->slider.configureSmoothTravel(*parameter);
        dial->slider.configureBipolarDetent();
        if (auto* parameter = processor.parameters.getParameter(id))
            dial->slider.onInitReset = [parameter]
            {
                const float initial = parameter->getDefaultValue();
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost(initial);
                parameter->endChangeGesture();
            };
    }
    if (attachToParameter)
        pointer->slider.onSavedStateReset = [this, pointer]
        {
            return restoreDialFromSavedState(*pointer);
        };
    pointer->slider.onValueChange = [this, pointer]
    {
        information.setText(
            (pointer->fullCaption.isNotEmpty() ? pointer->fullCaption + " | " : pointer->label.getText() + "\n") + pointer->help,
            juce::dontSendNotification);
    };
    dials.push_back(std::move(dial));
    return pointer;
}

bool VortexAudioProcessorEditor::restoreDialFromSavedState(Dial& dial)
{
    if (dial.parameterId.isEmpty())
        return false;
    const auto saved = processor.getSavedParameterValue(dial.parameterId);
    if (! saved.has_value())
        return false;
    dial.slider.setValue(*saved, juce::sendNotificationSync);
    information.setText(
        "RESTORED: " + (dial.fullCaption.isNotEmpty() ? dial.fullCaption : dial.label.getText()) + " = "
            + dial.slider.getTextFromValue(dial.slider.getValue())
            + "\nReturned to the value stored in the current saved state.",
        juce::dontSendNotification);
    return true;
}

void VortexAudioProcessorEditor::refreshComponentTheme()
{
    const auto& palette = processor.componentPalette();
    observedThemeRevision = processor.componentThemeRevision();
    if (themeDial != nullptr) themeDial->slider.setValue(palette.themePercent.value_or(50.0), juce::dontSendNotification);
    lookAndFeel.setThemePalette(palette);
    zoomMenuLookAndFeel.setThemePalette(palette);
    for (auto& panel : sequencerPanels) if (panel != nullptr) panel->refreshComponentTheme(palette);
    const auto apply = [&](const auto& self, juce::Component& component) -> void
    {
        const auto update = [&](int id)
        {
            if (!component.isColourSpecified(id)) return;
            const juce::Identifier key("themeFactory_" + juce::String(id));
            auto& properties = component.getProperties();
            if (!properties.contains(key)) properties.set(key, component.findColour(id).toString());
            const auto base = juce::Colour::fromString(properties[key].toString());
            component.setColour(id,templateTheme::mapColour(palette,base));
        };
        if (auto* label = dynamic_cast<ParameterDragLabel*>(&component)) label->refreshThemeColour();
        else if (dynamic_cast<juce::Label*>(&component) != nullptr)
        {
            update(juce::Label::textColourId); update(juce::Label::backgroundColourId); update(juce::Label::outlineColourId);
        }
        if (dynamic_cast<juce::Slider*>(&component) != nullptr)
        {
            update(juce::Slider::textBoxTextColourId); update(juce::Slider::textBoxBackgroundColourId); update(juce::Slider::textBoxOutlineColourId);
        }
        else if (dynamic_cast<juce::ComboBox*>(&component) != nullptr)
        {
            update(juce::ComboBox::backgroundColourId); update(juce::ComboBox::textColourId);
            update(juce::ComboBox::outlineColourId); update(juce::ComboBox::arrowColourId);
        }
        else
        {
            if (dynamic_cast<juce::ToggleButton*>(&component) != nullptr) update(juce::ToggleButton::textColourId);
            if (dynamic_cast<juce::ListBox*>(&component) != nullptr)
            { update(juce::ListBox::backgroundColourId); update(juce::ListBox::outlineColourId); }
            else if (dynamic_cast<juce::TreeView*>(&component) != nullptr)
            { update(juce::TreeView::backgroundColourId); update(juce::TreeView::linesColourId); }
            else
                for (int i=0;i<component.getNumChildComponents();++i) self(self,*component.getChildComponent(i));
        }
        component.repaint();
    };
    apply(apply,content);
    repaint();
}

void VortexAudioProcessorEditor::updateThemeDialogStacking()
{
    if (componentThemeEditor != nullptr)
        componentThemeEditor->setExternalDialogActive(presetChooserActive || presetOverwriteWindow != nullptr
            || presetDeleteWindow != nullptr || presetFolderNameWindow != nullptr
            || (sequencerPanel != nullptr && sequencerPanel->isSequenceChooserActive()));
}

juce::Colour VortexAudioProcessorEditor::colourBarColour() const
{
    return templateTheme::colour(processor.componentPalette(), templateTheme::effectTop);
}

juce::Colour VortexAudioProcessorEditor::panelAccent(int filterIndex) const
{
    return templateTheme::colour(processor.componentPalette(), filterIndex == 2
        ? templateTheme::phaserHeader : templateTheme::effectAccent);
}

void VortexAudioProcessorEditor::paintPanelSurround(
    juce::Graphics& g, juce::Rectangle<float> area, float globalY) const
{
    const float theme = static_cast<float>(processor.componentPalette().themePercent.value_or(50.0));
    templateTheme::paintSurround(g,area,globalY,designWidth,expandedDesignHeight,
                                  vortexBackdrop,theme,processor.componentPalette());
}

void VortexAudioProcessorEditor::updateContextSensitiveHelp()
{
    repaint();
}
void VortexAudioProcessorEditor::setPresetBrowserOpen(bool shouldOpen)
{
    presetBrowserOpen = shouldOpen;
    presetBrowserButton.setToggleState(shouldOpen,
                                       juce::dontSendNotification);
    if (shouldOpen)
    {
        const auto root = VortexAudioProcessor::getPresetsDirectory();
        root.createDirectory();
        if (! selectedPresetFolder.isDirectory()
            || (selectedPresetFolder != root
                && ! selectedPresetFolder.isAChildOf(root)))
            selectedPresetFolder = root;
        rebuildPresetFolderTree();
        information.setText(
            "PRESET BROWSER | Choose a folder, then click a preset to load it.\nSAVE overwrites the current preset; SAVE AS creates a new preset or copy.",
            juce::dontSendNotification);
    }
    updatePresetBrowserVisibility();
}

void VortexAudioProcessorEditor::setEffectPage(int page, bool remember)
{
    if (page<0 || page>=effectPageCount) return;
    effectPage=page;
    if (remember)
        processor.setInstanceEffectPage(page);
    for (size_t i=0; i<effectPageButtons.size(); ++i)
        effectPageButtons[i].setToggleState(static_cast<int>(i)==effectPage,juce::dontSendNotification);
    juce::String pageHelp;
    if (effectPage==0) pageHelp="CHORUS | PHASER | DOUBLER | FLANGER";
    else
        for (int e=(effectPage-1)*4; e<juce::jmin(effectPage*4,vortex::expansion::engineCount); ++e)
        {
            if (pageHelp.isNotEmpty()) pageHelp += " | ";
            pageHelp += juce::String(vortex::expansion::engines[static_cast<size_t>(e)].name).toUpperCase();
        }
    if(effectPage==3) pageHelp += " | FX MIX";
    information.setText("FX PAGE " + juce::String(effectPage+1) + " / " + juce::String(effectPageCount) + " | " + pageHelp
        + "\nAll enabled engines continue to process on every page.",juce::dontSendNotification);
    updatePresetBrowserVisibility();
    if (midiLearnOverlay != nullptr && midiLearnOverlay->isVisible()) midiLearnOverlay->refresh();
}

VortexAudioProcessorEditor::Dial* VortexAudioProcessorEditor::getMixLevelDial(int index) const
{
    if (index < 0 || index >= vortex::levelPins::count) return nullptr;
    return index < 4 ? effectLevelDials[static_cast<size_t>(index)]
                     : expansionDials[static_cast<size_t>(index - 4)].back();
}

void VortexAudioProcessorEditor::createLevelPins()
{
    for (int index = 0; index < vortex::levelPins::count; ++index)
    {
        const auto i = static_cast<size_t>(index);
        auto* original = getMixLevelDial(index);
        original->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 42, 16);
        auto* copy = addDial(original->parameterId.toRawUTF8(),
            original->label.getText().toRawUTF8(), original->help.toRawUTF8());
        pinnedLevelDials[i] = copy;
        copy->fullCaption = original->fullCaption;
        copy->label.setUnassignedColour(effectHeaderColours[i < 4 ? i : (i - 4) % 4]);
        copy->slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        copy->slider.setDoubleClickReturnValue(true, 100.0);
        copy->label.setTooltip(original->label.getTooltip());
        copy->slider.setTooltip(original->slider.getTooltip());
        copy->slider.setVisible(false);
        copy->label.setVisible(false);

        auto& led = levelPinButtons[i];
        led.setName(original->fullCaption + " PIN");
        led.setButtonText({});
        led.setClickingTogglesState(false);
        led.getProperties().set("statusLedOnly", true);
        led.getProperties().set("levelPinLed", true);
        led.getProperties().set("activeColour", juce::Colour(0xff61d883).toString());
        led.setTooltip("Pin this level to the toolbar, or remove it. Up to five pins are saved with each preset.");
        led.onClick = [this, index]
        {
            const auto before = processor.getLevelPins();
            const auto after = vortex::levelPins::toggle(before, index);
            if (before == after)
            {
                information.setText("FX MIX | Five levels already pinned. Unpin one before adding another.",
                    juce::dontSendNotification);
                return;
            }
            processor.setLevelPins(after);
            refreshLevelPins();
            const auto layout = vortex::levelPins::decode(after);
            const bool pinned = std::find(layout.begin(), layout.end(), index) != layout.end();
            information.setText(getMixLevelDial(index)->fullCaption +
                (pinned ? " | Pinned to toolbar." : " | Removed from toolbar."), juce::dontSendNotification);
        };
        content.addChildComponent(led);
    }
}

void VortexAudioProcessorEditor::layoutLevelPins()
{
    const auto layout = vortex::levelPins::decode(displayedLevelPins);
    for (int slot = 0; slot < vortex::levelPins::limit; ++slot)
    {
        const auto index = layout[static_cast<size_t>(slot)];
        if (index < 0) break;
        auto* dial = pinnedLevelDials[static_cast<size_t>(index)];
        const int centre = 324 + 63 * slot;
        dial->label.setBounds(centre - 31, 2, 62, 12);
        dial->slider.setBounds(centre - 20, 15, 40, 34);
    }
}

void VortexAudioProcessorEditor::refreshLevelPins()
{
    displayedLevelPins = processor.getLevelPins();
    const auto layout = vortex::levelPins::decode(displayedLevelPins);
    for (int index = 0; index < vortex::levelPins::count; ++index)
    {
        const auto i = static_cast<size_t>(index);
        const bool pinned = std::find(layout.begin(), layout.end(), index) != layout.end();
        auto* copy = pinnedLevelDials[i];
        copy->label.setVisible(pinned);
        copy->slider.setVisible(pinned);
        levelPinButtons[i].setToggleState(pinned, juce::dontSendNotification);
        levelPinButtons[i].setVisible(!presetBrowserOpen && effectPage == 3);
    }
    layoutLevelPins();
    if (midiLearnOverlay != nullptr && midiLearnOverlay->isVisible()) midiLearnOverlay->refresh();
}

void VortexAudioProcessorEditor::updatePresetBrowserVisibility()
{
    for (const auto& dial : dials)
    {
        if (std::find(pinnedLevelDials.begin(), pinnedLevelDials.end(), dial.get()) != pinnedLevelDials.end())
            continue; // Managed by refreshLevelPins(), independently of the page.
        const bool isEffectLevel =
            std::find(effectLevelDials.begin(), effectLevelDials.end(), dial.get())
                != effectLevelDials.end();
        const bool visible = isEffectLevel ? (!presetBrowserOpen && effectPage==3)
            : (dial.get() == themeDial ? !presetBrowserOpen
                : (dial.get() == browserMixDial ? presetBrowserOpen : !presetBrowserOpen));
        dial->slider.setVisible(visible);
        dial->label.setVisible(visible);
    }
    const bool original = !presetBrowserOpen && effectPage == 0;
    for (auto* dial : effectDials) { dial->slider.setVisible(original); dial->label.setVisible(original); }
    for (auto* dial : phaserDetailDials) { dial->slider.setVisible(original); dial->label.setVisible(original); }
    for (auto& button : effectEnabledButtons) button.setVisible(original);
    for (auto& button : chorusModeButtons) button.setVisible(original);
    for (auto& guide : sweepGuideHotspots) guide.setVisible(original);
    for (size_t e=0; e<expansionDials.size(); ++e)
    {
        const bool visible=!presetBrowserOpen && effectPage == 1 + static_cast<int>(e / 4);
        for (size_t c=0;c<expansionDials[e].size();++c)
        {
            auto* dial=expansionDials[e][c];
            const bool show=c==expansionDials[e].size()-1 ? (!presetBrowserOpen && effectPage==3) : visible;
            dial->slider.setVisible(show); dial->label.setVisible(show);
        }
        expansionPower[e].setVisible(visible);
        expansionGuideHotspots[e].setVisible(visible);
    }
    refreshLevelPins();
    if(pumperGraph!=nullptr) pumperGraph->setVisible(!presetBrowserOpen && effectPage==3);
    effectPageHeading.setVisible(!presetBrowserOpen);
    for (auto& button : effectPageButtons) button.setVisible(!presetBrowserOpen);
    information.setVisible(! presetBrowserOpen);
    if (presetBrowserOpen) setMidiLearnOpen(false);
    midiLearnButton.setVisible(! presetBrowserOpen);
    randomButton.setVisible(! presetBrowserOpen);
    mixLockButton.setVisible(! presetBrowserOpen);
    presetFolderLabel.setVisible(presetBrowserOpen);
    presetListLabel.setVisible(presetBrowserOpen);
    presetFolderTree.setVisible(presetBrowserOpen);
    presetList.setVisible(presetBrowserOpen);
    presetSaveButton.setVisible(presetBrowserOpen);
    presetSaveAsButton.setVisible(presetBrowserOpen);
    presetOpenFolderButton.setVisible(presetBrowserOpen);
    resized();
    repaint();
}

void VortexAudioProcessorEditor::updateZoomTooltip()
{
    const int percentage = juce::jlimit(75, 300, juce::roundToInt(
        100.0f * static_cast<float>(getWidth()) / designWidth));
    const juce::String tooltip = "GUI ZOOM | " + juce::String(percentage)
        + "%. Click to choose a zoom level.";
    logoHotspot.setTooltip(tooltip);
    versionLabel.setTooltip(tooltip);
}

void VortexAudioProcessorEditor::applyZoom(int percentage)
{
    percentage = juce::jlimit(75, 300, percentage);
    setSize(juce::roundToInt(designWidth * percentage * 0.01f),
            juce::roundToInt(activeDesignHeight() * percentage * 0.01f));
    updateZoomTooltip();
    information.setText("GUI ZOOM: " + juce::String(percentage) + "%\n"
        + juce::String(getWidth()) + " x " + juce::String(getHeight()) + " px",
        juce::dontSendNotification);
    processor.setInstanceZoom(percentage);
    lastInstanceZoomSeen = percentage;
}

void VortexAudioProcessorEditor::setZoomAsDefault()
{
    defaultZoomPercent = juce::jlimit(75, 300, juce::roundToInt(
        100.0f * static_cast<float>(getWidth()) / designWidth));
    saveInterfaceSettings(true);
    information.setText("GUI ZOOM | " + juce::String(defaultZoomPercent)
        + "% is now the default for new instances.", juce::dontSendNotification);
}

void VortexAudioProcessorEditor::showZoomMenu()
{
    // Clicking the logo again dismisses the existing popup; clicking away
    // retains JUCE's normal focus-loss dismissal.
    if (zoomMenuOpen)
    {
        // Keep the flag until the async popup completion callback fires.
        juce::PopupMenu::dismissAllActiveMenus();
        return;
    }
    // The popup may lose focus before the logo's click arrives. Do not
    // interpret that same click as a request to reopen the dismissed menu.
    if (juce::Time::getMillisecondCounter() - lastZoomMenuCloseMs < 180u)
        return;
    static constexpr std::array<int, 10> zoomLevels
        { 75, 100, 125, 150, 175, 200, 225, 250, 275, 300 };
    const int activePercent = juce::jlimit(75, 300, juce::roundToInt(
        100.0f * static_cast<float>(getWidth()) / designWidth));
    zoomMenuLookAndFeel.setPopupBorderColour(panelAccent(1));
    lookAndFeel.setPopupBorderColour(panelAccent(1));
    juce::PopupMenu menu;
    menu.setLookAndFeel(&zoomMenuLookAndFeel);
    menu.addSectionHeader("GUI Zoom: " + juce::String(activePercent) + "%");
    for (int index = 0; index < static_cast<int>(zoomLevels.size()); ++index)
    {
        const auto percentage = zoomLevels[static_cast<size_t>(index)];
        menu.addItem(index + 1, juce::String(percentage) + "%",
            true, activePercent == percentage);
    }
    menu.addSeparator();
    menu.addItem(100, "Set as Default");
    zoomMenuOpen = true;
    juce::Component::SafePointer<VortexAudioProcessorEditor> safeThis(this);
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetComponent(&logoHotspot)
            .withTargetScreenArea(logoHotspot.getScreenBounds())
            .withPreferredPopupDirection(
                juce::PopupMenu::Options::PopupDirection::downwards)
            .withMinimumWidth(75)
            .withMaximumNumColumns(1)
            .withStandardItemHeight(19),
        [safeThis](int selected)
        {
            if (safeThis == nullptr)
                return;
            safeThis->zoomMenuOpen = false;
            safeThis->lastZoomMenuCloseMs = juce::Time::getMillisecondCounter();
            if (selected == 100)
                safeThis->setZoomAsDefault();
            else if (selected >= 1 && selected <= static_cast<int>(zoomLevels.size()))
                safeThis->applyZoom(zoomLevels[static_cast<size_t>(selected - 1)]);
        });
}

void VortexAudioProcessorEditor::storeLowerPanelState()
{
    const auto state = (selectedSequencerBank << 2) | (envelopeViewSelected ? 2 : 0)
        | (sequencerOpen ? 1 : 0);
    if (processor.getEditorLowerPanelState() != state)
    {
        processor.setEditorLowerPanelState(state);
        processor.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    }
}

void VortexAudioProcessorEditor::restoreLowerPanelView()
{
    const auto state = processor.getEditorLowerPanelState();
    if (state < 0) return;
    const int bank = state >> 2;
    const bool env = (state & 2) != 0;
    if (env == envelopeViewSelected && bank == selectedSequencerBank
        && sequencerOpen == ((state & 1) != 0)) return;
    if (sequencerPanel != nullptr) sequencerPanel->setVisible(false);
    envelopeViewSelected = env;
    selectedSequencerBank = bank;
    for (auto& panel : sequencerPanels) if (panel) panel->setEnvView(env);
    sequencerPanel = sequencerPanels[static_cast<size_t>(bank)].get();
    setSequencerOpen((state & 1) != 0);
    if (sequencerPanel != nullptr) sequencerPanel->setVisible(sequencerOpen);
    updateSequencerTargetHighlights();
}

void VortexAudioProcessorEditor::setSequencerOpen(bool shouldOpen)
{
    if (sequencerOpen == shouldOpen)
        return;

    const float scale = juce::jlimit(
        0.75f, 3.0f,
        static_cast<float>(getWidth()) / static_cast<float>(designWidth));
    sequencerOpen = shouldOpen;
    storeLowerPanelState();
    sequencerButton.setToggleState(shouldOpen, juce::dontSendNotification);
    if (sequencerPanel != nullptr)
        sequencerPanel->setVisible(shouldOpen);
    if (auto* editorConstrainer = getConstrainer())
        editorConstrainer->setFixedAspectRatio(
            static_cast<double>(designWidth)
                / static_cast<double>(activeDesignHeight()));
    setResizeLimits(695, juce::roundToInt(activeDesignHeight() * 0.75f),
                    2778, activeDesignHeight() * 3);
    setSize(juce::roundToInt(static_cast<float>(designWidth) * scale),
            juce::roundToInt(static_cast<float>(activeDesignHeight()) * scale));
    saveInterfaceSettings();
    resized();
    repaint();
}

void VortexAudioProcessorEditor::updateSequencerTargetHighlights()
{
    if (sequencerPanel == nullptr)
        return;

    const auto highlights = processor.getTargetHighlights();
    for (const auto& dial : dials)
    {
        const auto choice = dial->label.parameterIdProvider != nullptr ? dial->targetChoice : 0;
        const int bank = highlights.sequencerOwners[static_cast<size_t>(choice)].bank;
        const bool envAssigned = highlights.envelopeOwners[static_cast<size_t>(vortex::sequencer::canonicalTargetChoice(choice))];
        dial->label.setTargetAppearance(bank >= 0 || envAssigned, bank>=0?processor.sequencerColour(bank):processor.envelopeColour());
    }
    sequencerPanel->updateTargetHighlights();
}

void VortexAudioProcessorEditor::updateEffectBypassAppearance()
{
    // A bypassed engine is silent but remains editable. Its controls are
    // dimmed, while the corresponding header guide stays inactive.
    static constexpr std::array<const char*, 4> enableIds {
        "chorusEnabled", "phaserEnabled", "flangerEnabled", "doublerEnabled" };
    bool changed = false;
    for (size_t i = 0; i < effectPanelEnabled.size(); ++i)
    {
        const auto* value = processor.parameters.getRawParameterValue(enableIds[i]);
        const auto live = processor.getSequencerAnimatedNormalised(enableIds[i]);
        const bool enabled = live.has_value() ? *live >= 0.5f : value == nullptr || value->load() >= 0.5f;
        if (effectPanelEnabled[i] != enabled)
        {
            effectPanelEnabled[i] = enabled;
            changed = true;
        }
    }
    for (size_t e=0; e<expansionPanelEnabled.size(); ++e)
    {
        const auto* raw=processor.parameters.getRawParameterValue(vortex::expansion::engines[e].powerId);
        const auto live = processor.getSequencerAnimatedNormalised(vortex::expansion::engines[e].powerId);
        const bool enabled=live.has_value() ? *live >= 0.5f : raw != nullptr && raw->load() >= 0.5f;
        if (enabled != expansionPanelEnabled[e]) { expansionPanelEnabled[e]=enabled; changed=true; }
    }
    if (! changed)
        return;

    const auto setDialAppearance = [](Dial* dial, bool enabled)
    {
        if (dial == nullptr)
            return;
        // Component alpha dims the existing colours without disabling
        // dragging, value edits, double-click reset or sequencer assignment.
        constexpr float bypassAlpha = 0.58f;
        dial->slider.setAlpha(enabled ? 1.0f : bypassAlpha);
        dial->label.setAlpha(enabled ? 1.0f : bypassAlpha);
        dial->slider.getProperties().set("effectBypassed", ! enabled);
        if (! enabled)
        {
            // While adjusting an inactive effect, show the actual parameter
            // position, not the sequencer's last animated display position.
            dial->slider.getProperties().remove("animatedNormalised");
            dial->slider.repaint();
        }
    };
    for (int i = 0; i < 6; ++i)
        setDialAppearance(effectDials[static_cast<size_t>(i)], effectPanelEnabled[0]);
    setDialAppearance(effectDials[24], effectPanelEnabled[0]);
    for (int i = 6; i < 9; ++i)
        setDialAppearance(effectDials[static_cast<size_t>(i)], effectPanelEnabled[1]);
    setDialAppearance(effectDials[19], effectPanelEnabled[1]);
    setDialAppearance(effectDials[25], effectPanelEnabled[1]);
    for (auto* dial : phaserDetailDials)
        setDialAppearance(dial, effectPanelEnabled[1]);
    for (int i = 9; i < 12; ++i)
        setDialAppearance(effectDials[static_cast<size_t>(i)], effectPanelEnabled[2]);
    for (int i = 20; i < 24; ++i)
        setDialAppearance(effectDials[static_cast<size_t>(i)], effectPanelEnabled[2]);
    for (int i = 12; i < 19; ++i)
        setDialAppearance(effectDials[static_cast<size_t>(i)], effectPanelEnabled[3]);
    // Top-row effect-level controls use the same editable dimming.
    setDialAppearance(effectLevelDials[0], effectPanelEnabled[0]);
    setDialAppearance(effectLevelDials[1], effectPanelEnabled[1]);
    setDialAppearance(effectLevelDials[2], effectPanelEnabled[3]);
    setDialAppearance(effectLevelDials[3], effectPanelEnabled[2]);

    for (size_t e=0; e<expansionDials.size(); ++e)
        for (auto* dial : expansionDials[e]) setDialAppearance(dial, expansionPanelEnabled[e]);
    for (int i = 0; i < vortex::levelPins::count; ++i)
    {
        auto* original = getMixLevelDial(i);
        auto* copy = pinnedLevelDials[static_cast<size_t>(i)];
        setDialAppearance(copy, !static_cast<bool>(original->slider.getProperties().getWithDefault("effectBypassed", false)));
    }
    repaint(); // Update the matching header guides immediately.
}

void VortexAudioProcessorEditor::updateAnimatedParameterDisplays()
{
    const bool animate = sequencerPanel != nullptr
                      && sequencerPanel->getAnimate();
    for (const auto& dial : dials)
    {
        const auto parameterId = dial->label.parameterIdProvider != nullptr
            ? dial->label.parameterIdProvider() : juce::String();
        const bool effectBypassed = static_cast<bool>(
            dial->slider.getProperties().getWithDefault("effectBypassed", false));
        const auto value = animate && dial->slider.isEnabled()
                           && ! effectBypassed
                           && parameterId.isNotEmpty()
            ? processor.getSequencerAnimatedNormalised(dial->targetChoice)
            : std::nullopt;
        auto& sliderProperties = dial->slider.getProperties();
        if (value.has_value())
        {
            const float displayPosition = dial->slider.animationPosition(processor.parameters.getParameter(parameterId), *value);
            const bool changed = ! sliderProperties.contains("animatedNormalised")
                || std::abs(static_cast<float>(
                       sliderProperties["animatedNormalised"]) - displayPosition)
                       > 0.000001f;
            if (changed)
            {
                sliderProperties.set("animatedNormalised", displayPosition);
                dial->slider.repaint();
            }
        }
        else if (sliderProperties.contains("animatedNormalised"))
        {
            sliderProperties.remove("animatedNormalised");
            dial->slider.repaint();
        }
    }

    const auto liveValue = [this, animate](const juce::String& id) -> std::optional<float>
    {
        return animate ? processor.getSequencerAnimatedNormalised(id) : std::nullopt;
    };
    const auto paintOnly = [](juce::Component& component, const juce::Identifier& key,
                             const juce::var& value)
    {
        auto& animationProperties = component.getProperties();
        if (value.isVoid())
        {
            if (!animationProperties.contains(key)) return;
            animationProperties.remove(key);
        }
        else
        {
            if (animationProperties.contains(key) && animationProperties[key] == value) return;
            animationProperties.set(key, value);
        }
        component.repaint();
    };
    const auto showToggle = [&paintOnly](juce::ToggleButton& button,
                                       std::optional<float> value, bool inverted = false)
    {
        paintOnly(button, "animatedToggleState", value.has_value()
            ? juce::var((*value >= 0.5f) != inverted) : juce::var());
    };
    // The top-bar power LED has the inverse meaning of the Bypass parameter.
    showToggle(bypassButton, liveValue("bypass"), true);
    static constexpr std::array<const char*,4> fxIds { "chorusEnabled","phaserEnabled","flangerEnabled","doublerEnabled" };
    for (size_t i=0;i<effectEnabledButtons.size();++i)
        showToggle(effectEnabledButtons[i],liveValue(fxIds[i]));
    for (size_t i=0;i<expansionPower.size();++i)
        showToggle(expansionPower[i],liveValue(vortex::expansion::engines[i].powerId));
    const auto chorus = liveValue("chorusMode");
    for (size_t i=0;i<chorusModeButtons.size();++i)
        paintOnly(chorusModeButtons[i],"animatedToggleState",chorus.has_value()
            ? juce::var(static_cast<size_t>(*chorus >= 0.5f) == i) : juce::var());
}

void VortexAudioProcessorEditor::randomiseEffectParameters()
{
    juce::Random random;
    const auto randomParam = [this, &random](const char* id, float low, float high)
    {
        setParameterActualValue(processor.parameters.getParameter(id),
                                low + random.nextFloat() * (high - low));
    };
    if (effectPage != 0)
    {
        const int first=(effectPage-1)*4;
        for (int e=first; e<juce::jmin(first+4,vortex::expansion::engineCount); ++e)
        {
            const auto& engine=vortex::expansion::engines[static_cast<size_t>(e)];
            for (int c=0; c<vortex::expansion::controlCount-1; ++c)
            {
                const auto& control=engine.controls[static_cast<size_t>(c)];
                if (vortex::expansion::isRhythmRate(e,c))
                {
                    const float choice=static_cast<float>(random.nextInt(vortex::rhythm::rateCount(e==8)));
                    randomParam(control.id,choice,choice);
                    continue;
                }
                if (vortex::expansion::isWaveControl(e,c))
                {
                    setParameterActualValue(processor.parameters.getParameter(control.id),static_cast<float>(random.nextInt(8)));
                    continue;
                }
                if(e==7 && c==2) {setParameterActualValue(processor.parameters.getParameter(control.id),static_cast<float>(1+random.nextInt(8)));continue;}
                const float span=control.hi-control.lo;
                // Concentrate random variations around the designed starting values.
                randomParam(control.id,juce::jmax(control.lo,control.initial-.3f*span),
                    juce::jmin(control.hi,control.initial+.3f*span));
            }
        }
        information.setText("RANDOMISE | Current effect page changed.\nSequencer, Power, levels, Mix and Output preserved.",juce::dontSendNotification);
        return;
    }
    randomParam("chorusRate", 0.15f, 2.5f);
    randomParam("chorusDepth", 3.0f, 20.0f);
    randomParam("chorusFeedback", 0.0f, 75.0f);
    randomParam("chorusPreDelay", 0.0f, 40.0f);
    randomParam("chorusWidth", 65.0f, 185.0f);
    randomParam("chorusVoices", 1.0f, 8.0f);
    randomParam("chorusLfoShape", 0.0f, 7.0f);
    randomParam("phaserRate", 0.10f, 2.5f);
    randomParam("phaserDepth", 20.0f, 90.0f);
    randomParam("phaserStages", 0.0f, 5.0f);
    randomParam("phaserCenter", 180.0f, 2400.0f);
    randomParam("phaserFeedback", -65.0f, 80.0f);
    randomParam("phaserStereo", 0.0f, 180.0f);
    randomParam("phaserLfoShape", 0.0f, 7.0f);
    randomParam("flangerRate", 0.10f, 2.0f);
    randomParam("flangerDepth", 20.0f, 90.0f);
    randomParam("flangerFeedback", -50.0f, 50.0f);
    randomParam("flangerPhase", 0.0f, 180.0f);
    randomParam("flangerOffset", 0.0f, 8.0f);
    randomParam("flangerShape", 0.0f, 7.0f);
    randomParam("flangerTone", 30.0f, 100.0f);
    randomParam("doublerTightness", 30.0f, 95.0f);
    randomParam("doublerDetune", 15.0f, 85.0f);
    randomParam("doublerSpread", 20.0f, 100.0f);
    randomParam("doublerPitchDepth", 20.0f, 170.0f);
    randomParam("doublerPitchRate", 10.0f, 85.0f);
    randomParam("doublerTiming", 5.0f, 145.0f);
    randomParam("doublerVoices", 2.0f, 8.0f);
    information.setText(
        "RANDOMISE | Modulation engines changed.\n"
        "Sequencer, Power, Mix and Output were preserved.",
        juce::dontSendNotification);
}

void VortexAudioProcessorEditor::loadFavouritePresets()
{
    favouritePresetPaths.clear();
    const auto file = VortexAudioProcessor::getSettingsDirectory()
        .getChildFile("Favourites.ini");
    if (! file.existsAsFile())
        return;

    juce::StringArray lines;
    lines.addLines(file.loadFileAsString());
    bool inFavourites = false;
    for (auto line : lines)
    {
        line = line.trim();
        if (line.startsWithChar('['))
        {
            inFavourites = line.equalsIgnoreCase("[Favourites]");
            continue;
        }
        if (! inFavourites || ! line.startsWithIgnoreCase("Preset="))
            continue;

        auto relativePath = line.substring(7).trim()
            .replaceCharacter('\\', '/');
        if (relativePath.isNotEmpty()
            && ! favouritePresetPaths.contains(relativePath, true))
            favouritePresetPaths.add(relativePath);
    }
}

void VortexAudioProcessorEditor::saveFavouritePresets() const
{
    const auto settingsDirectory =
        VortexAudioProcessor::getSettingsDirectory();
    settingsDirectory.createDirectory();
    juce::String contents("[Favourites]\r\n");
    for (const auto& relativePath : favouritePresetPaths)
        contents += "Preset=" + relativePath + "\r\n";
    settingsDirectory.getChildFile("Favourites.ini")
        .replaceWithText(contents, false, false, "\r\n");
}

bool VortexAudioProcessorEditor::isPresetFavourite(
    const juce::File& file) const
{
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    if (! file.existsAsFile()
        || (file.getParentDirectory() != root
            && ! file.isAChildOf(root)))
        return false;

    const auto relativePath = file.getRelativePathFrom(root)
        .replaceCharacter('\\', '/');
    return favouritePresetPaths.contains(relativePath, true);
}

juce::Array<juce::File>
VortexAudioProcessorEditor::favouritePresetFiles() const
{
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    juce::Array<juce::File> files;
    for (const auto& relativePath : favouritePresetPaths)
    {
        const auto file = root.getChildFile(relativePath);
        if (file.existsAsFile() && file.hasFileExtension(presetFileExtension)
            && (file.getParentDirectory() == root || file.isAChildOf(root)))
            files.addIfNotAlreadyThere(file);
    }
    std::sort(files.begin(), files.end(),
              [](const juce::File& first, const juce::File& second)
              {
                  const int nameOrder = first.getFileNameWithoutExtension()
                      .compareNatural(second.getFileNameWithoutExtension(),
                                      true);
                  return nameOrder != 0
                      ? nameOrder < 0
                      : first.getFullPathName().compareNatural(
                            second.getFullPathName(), true) < 0;
              });
    return files;
}

juce::Array<juce::File>
VortexAudioProcessorEditor::navigationPresetFiles() const
{
    if (favouritesViewSelected)
        return favouritePresetFiles();

    const auto root = VortexAudioProcessor::getPresetsDirectory();
    auto folder = currentPresetFile.existsAsFile()
        ? currentPresetFile.getParentDirectory()
        : selectedPresetFolder;
    if (! folder.isDirectory()
        || (folder != root && ! folder.isAChildOf(root)))
        folder = root;
    return presetFilesInFolder(folder);
}

void VortexAudioProcessorEditor::togglePresetFavourite(
    const juce::File& file)
{
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    if (! file.existsAsFile()
        || (file.getParentDirectory() != root && ! file.isAChildOf(root)))
        return;

    const auto relativePath = file.getRelativePathFrom(root)
        .replaceCharacter('\\', '/');
    const int existing = favouritePresetPaths.indexOf(relativePath, true);
    if (existing >= 0)
        favouritePresetPaths.remove(existing);
    else
        favouritePresetPaths.add(relativePath);
    saveFavouritePresets();
    refreshPresetList();
}

void VortexAudioProcessorEditor::copyPreset(const juce::File& file)
{
    if (! file.existsAsFile() || ! file.hasFileExtension(presetFileExtension))
        return;
    copiedPresetFile = file;
    information.setText(
        "PRESET COPIED: " + file.getFileNameWithoutExtension()
            + "\nRight-click a real preset folder or preset list and choose Paste preset here.",
        juce::dontSendNotification);
}

void VortexAudioProcessorEditor::pastePresetIntoFolder(
    const juce::File& folder)
{
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    if (! copiedPresetFile.existsAsFile() || ! folder.isDirectory()
        || (folder != root && ! folder.isAChildOf(root)))
        return;

    const auto baseName = copiedPresetFile.getFileNameWithoutExtension();
    auto destination = folder.getChildFile(
        baseName + presetFileExtension);
    if (destination.exists())
    {
        destination = folder.getChildFile(
            baseName + " Copy" + presetFileExtension);
        int copyNumber = 2;
        while (destination.exists())
            destination = folder.getChildFile(
                baseName + " Copy " + juce::String(copyNumber++)
                    + presetFileExtension);
    }

    if (! copiedPresetFile.copyFileTo(destination))
    {
        information.setText(
            "PRESET PASTE FAILED | The preset file could not be copied.",
            juce::dontSendNotification);
        return;
    }

    selectedPresetFolder = folder;
    favouritesViewSelected = false;
    rebuildPresetFolderTree();
    information.setText(
        "PRESET PASTED: " + destination.getFileNameWithoutExtension()
            + "\nThe copy is independent of the original and can be edited or saved normally.",
        juce::dontSendNotification);
}

void VortexAudioProcessorEditor::showPresetContextMenu(
    const juce::File& file, juce::Point<int> position)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    if (file.existsAsFile())
        menu.addItem(1, "Copy");
    menu.addItem(2, "Paste",
                 copiedPresetFile.existsAsFile()
                    && ! favouritesViewSelected
                    && selectedPresetFolder.isDirectory());
    if (file.existsAsFile() && file.hasFileExtension(presetFileExtension))
    {
        menu.addSeparator();
        menu.addItem(3, "Delete");
    }
    lookAndFeel.setPopupBorderColour(panelAccent(1));
    const auto safeThis = juce::Component::SafePointer<
        VortexAudioProcessorEditor>(this);
    const auto destinationFolder = selectedPresetFolder;
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetScreenArea({ position.x, position.y, 1, 1 })
            .withMinimumWidth(150),
        [safeThis, file, destinationFolder](int result)
        {
            if (auto* editor = safeThis.getComponent())
            {
                if (result == 1)
                    editor->copyPreset(file);
                else if (result == 2)
                    editor->pastePresetIntoFolder(destinationFolder);
                else if (result == 3)
                    editor->confirmDeletePreset(file);
            }
        });
}

void VortexAudioProcessorEditor::confirmDeletePreset(const juce::File& file)
{
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    if (closingEditor || presetDeleteWindow != nullptr
        || presetOverwriteWindow != nullptr
        || ! file.existsAsFile() || ! file.hasFileExtension(presetFileExtension)
        || ! file.isAChildOf(root))
        return;

    presetDeleteWindow = std::make_unique<juce::AlertWindow>(
        "Delete Preset?",
        "Are you sure you want to delete the preset '" + file.getFileNameWithoutExtension()
            + "'?\n\nThe preset will be moved to the system Recycle Bin or Trash.",
        juce::AlertWindow::WarningIcon, this);
    presetDeleteWindow->setLookAndFeel(&lookAndFeel);
    presetDeleteWindow->addButton("Cancel", 0,
        juce::KeyPress(juce::KeyPress::escapeKey, 0, 0));
    presetDeleteWindow->addButton("Delete", 1);

    const auto safeThis = juce::Component::SafePointer<
        VortexAudioProcessorEditor>(this);
    updateThemeDialogStacking();
    presetDeleteWindow->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safeThis, file](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->closingEditor
                    || editor->presetDeleteWindow == nullptr)
                    return;

                editor->presetDeleteWindow->setLookAndFeel(nullptr);
                editor->presetDeleteWindow.reset();
                if (result != 1)
                    return;

                const auto rootDirectory = VortexAudioProcessor::getPresetsDirectory();
                if (! file.existsAsFile() || ! file.hasFileExtension(presetFileExtension)
                    || ! file.isAChildOf(rootDirectory) || ! file.moveToTrash())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Preset Deletion Failed",
                        "The preset could not be moved to the system Recycle Bin or Trash.",
                        "OK", editor);
                    return;
                }

                const auto relativePath = file.getRelativePathFrom(rootDirectory)
                    .replaceCharacter('\\', '/');
                const int favouriteIndex = editor->favouritePresetPaths.indexOf(relativePath, true);
                if (favouriteIndex >= 0)
                {
                    editor->favouritePresetPaths.remove(favouriteIndex);
                    editor->saveFavouritePresets();
                }
                if (editor->copiedPresetFile == file)
                    editor->copiedPresetFile = juce::File();
                if (editor->processor.getCurrentPresetFile() == file)
                    editor->processor.parameters.state.removeProperty("currentPresetPath", nullptr);
                if (editor->currentPresetFile == file)
                    editor->currentPresetFile = juce::File();

                editor->refreshPresetList();
                editor->information.setText(
                    "PRESET DELETED: " + file.getFileNameWithoutExtension()
                        + "\nThe preset has been moved to the system Recycle Bin or Trash.",
                    juce::dontSendNotification);
            }),
        false);
}

void VortexAudioProcessorEditor::showCreatePresetFolderDialog(
    const juce::File& parentFolder)
{
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    if (! parentFolder.isDirectory()
        || (parentFolder != root && ! parentFolder.isAChildOf(root)))
        return;

    presetFolderNameWindow = std::make_unique<juce::AlertWindow>(
        "New Preset Folder",
        "Enter a name for the new folder inside "
            + (parentFolder == root ? juce::String("Presets")
                                    : parentFolder.getFileName()) + ".",
        juce::AlertWindow::NoIcon);
    presetFolderNameWindow->setLookAndFeel(&lookAndFeel);
    presetFolderNameWindow->addTextEditor(
        "folderName", {}, "Folder name:");
    presetFolderNameWindow->addButton(
        "Create", 1,
        juce::KeyPress(juce::KeyPress::returnKey, 0, 0));
    presetFolderNameWindow->addButton(
        "Cancel", 0,
        juce::KeyPress(juce::KeyPress::escapeKey, 0, 0));

    const auto safeThis = juce::Component::SafePointer<
        VortexAudioProcessorEditor>(this);
    updateThemeDialogStacking();
    presetFolderNameWindow->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safeThis, parentFolder](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->presetFolderNameWindow == nullptr)
                    return;

                const auto name = editor->presetFolderNameWindow
                    ->getTextEditorContents("folderName").trim();
                editor->presetFolderNameWindow->setLookAndFeel(nullptr);
                editor->presetFolderNameWindow.reset();
                if (result != 1)
                    return;

                if (name.isEmpty() || name == "." || name == ".."
                    || name.containsAnyOf("\\/:*?\"<>|")
                    || name.endsWithChar('.') || name.endsWithChar(' '))
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Invalid Folder Name",
                        "Please use a normal folder name without \\ / : * ? \" < > | or a trailing dot.",
                        "OK", editor);
                    return;
                }

                const auto folder = parentFolder.getChildFile(name);
                if (folder.exists())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Folder Already Exists",
                        "A file or folder with that name already exists.",
                        "OK", editor);
                    return;
                }

                const auto createResult = folder.createDirectory();
                if (createResult.failed())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Folder Creation Failed",
                        createResult.getErrorMessage(), "OK", editor);
                    return;
                }

                editor->selectedPresetFolder = folder;
                editor->favouritesViewSelected = false;
                editor->rebuildPresetFolderTree();
            }),
        false);
}

void VortexAudioProcessorEditor::confirmDeletePresetFolder(
    const juce::File& folder)
{
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    if (! folder.isDirectory() || folder == root
        || ! folder.isAChildOf(root))
        return;

    const bool hasContents = folder.getNumberOfChildFiles(
        juce::File::findFilesAndDirectories) > 0;
    const auto message = hasContents
        ? "Delete the folder '" + folder.getFileName()
            + "' and everything inside it?\n\nThis moves the folder, presets and subfolders to the system Recycle Bin or Trash."
        : "Delete the empty folder '" + folder.getFileName()
            + "'?\n\nThis moves it to the system Recycle Bin or Trash.";
    const auto safeThis = juce::Component::SafePointer<
        VortexAudioProcessorEditor>(this);
    juce::AlertWindow::showOkCancelBox(
        juce::AlertWindow::WarningIcon,
        "Delete Preset Folder", message,
        "Delete", "Cancel", this,
        juce::ModalCallbackFunction::create(
            [safeThis, folder](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || result != 1)
                    return;

                const bool containedCurrentPreset =
                    editor->currentPresetFile.existsAsFile()
                    && editor->currentPresetFile.isAChildOf(folder);
                const bool containedCopiedPreset =
                    editor->copiedPresetFile.existsAsFile()
                    && editor->copiedPresetFile.isAChildOf(folder);
                if (! folder.moveToTrash())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Folder Deletion Failed",
                        "The preset folder could not be moved to the system Recycle Bin or Trash.",
                        "OK", editor);
                    return;
                }

                const auto rootDirectory =
                    VortexAudioProcessor::getPresetsDirectory();
                bool favouritesChanged = false;
                for (int index = editor->favouritePresetPaths.size();
                     --index >= 0;)
                {
                    const auto favouriteFile = rootDirectory.getChildFile(
                        editor->favouritePresetPaths[index]);
                    if (favouriteFile.isAChildOf(folder))
                    {
                        editor->favouritePresetPaths.remove(index);
                        favouritesChanged = true;
                    }
                }
                if (favouritesChanged)
                    editor->saveFavouritePresets();
                if (containedCopiedPreset)
                    editor->copiedPresetFile = juce::File();
                if (containedCurrentPreset)
                {
                    editor->currentPresetFile = juce::File();
                    editor->processor.parameters.state.removeProperty(
                        "currentPresetPath", nullptr);
                }

                editor->selectedPresetFolder = rootDirectory;
                editor->favouritesViewSelected = false;
                editor->rebuildPresetFolderTree();
                editor->updatePresetNavigationDisplay();
            }));
}

void VortexAudioProcessorEditor::showPresetFolderContextMenu(
    const juce::File& folder, bool favourites, juce::Point<int> position)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    menu.addItem(1, "New folder...");
    menu.addItem(2, "Delete folder...",
                 ! favourites
                    && folder != VortexAudioProcessor::getPresetsDirectory()
                    && folder.isDirectory());
    menu.addSeparator();
    menu.addItem(3, "Paste preset here",
                 ! favourites && copiedPresetFile.existsAsFile()
                    && folder.isDirectory());
    lookAndFeel.setPopupBorderColour(panelAccent(1));
    const auto safeThis = juce::Component::SafePointer<
        VortexAudioProcessorEditor>(this);
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetScreenArea({ position.x, position.y, 1, 1 })
            .withMinimumWidth(150),
        [safeThis, folder, favourites](int result)
        {
            if (auto* editor = safeThis.getComponent())
            {
                if (result == 1)
                    editor->showCreatePresetFolderDialog(
                        favourites
                            ? VortexAudioProcessor::getPresetsDirectory()
                            : folder);
                else if (result == 2)
                    editor->confirmDeletePresetFolder(folder);
                else if (result == 3)
                    editor->pastePresetIntoFolder(folder);
            }
        });
}

void VortexAudioProcessorEditor::rebuildPresetFolderTree()
{
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    root.createDirectory();
    presetFolderTree.setRootItem(nullptr);
    presetFolderRoot.reset();
    presetFolderRoot = std::make_unique<FolderTreeItem>(
        root,
        [this](const juce::File& folder, bool favourites)
        {
            if (favourites)
                selectFavouritePresets();
            else
                selectPresetFolder(folder);
        },
        [this](const juce::File& folder, bool favourites,
               juce::Point<int> position)
        {
            showPresetFolderContextMenu(folder, favourites, position);
        });
    presetFolderTree.setRootItem(presetFolderRoot.get());
    presetFolderRoot->setOpen(true);

    auto target = selectedPresetFolder;
    if (! target.isDirectory()
        || (target != root && ! target.isAChildOf(root)))
        target = root;

    if (auto* item = presetFolderRoot->findItemForDirectory(
            target, favouritesViewSelected))
    {
        for (auto* parent = item->getParentItem(); parent != nullptr;
             parent = parent->getParentItem())
            parent->setOpen(true);
        item->setSelected(true, true, juce::sendNotification);
        presetFolderTree.scrollToKeepItemVisible(item);
    }
    else
    {
        selectedPresetFolder = root;
        presetFolderRoot->setSelected(true, true, juce::sendNotification);
    }
}

void VortexAudioProcessorEditor::selectPresetFolder(
    const juce::File& folder)
{
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    if (! folder.isDirectory()
        || (folder != root && ! folder.isAChildOf(root)))
        return;

    favouritesViewSelected = false;
    selectedPresetFolder = folder;
    refreshPresetList();
}

void VortexAudioProcessorEditor::selectFavouritePresets()
{
    favouritesViewSelected = true;
    refreshPresetList();
}

void VortexAudioProcessorEditor::refreshPresetList()
{
    visiblePresetFiles = favouritesViewSelected
        ? favouritePresetFiles()
        : presetFilesInFolder(selectedPresetFolder);

    presetList.updateContent();
    presetList.deselectAllRows();
    if ((favouritesViewSelected && isPresetFavourite(currentPresetFile))
        || (! favouritesViewSelected
            && currentPresetFile.getParentDirectory() == selectedPresetFolder))
        for (int index = 0; index < visiblePresetFiles.size(); ++index)
            if (visiblePresetFiles[index] == currentPresetFile)
            {
                selectedPresetBrowserColumn = index % 2;
                presetList.selectRow(index / 2);
                break;
            }
    presetList.repaint();
    updatePresetNavigationDisplay();
}

void VortexAudioProcessorEditor::updatePresetNavigationDisplay()
{
    const auto files = navigationPresetFiles();
    const bool hasPresets = ! files.isEmpty();
    previousPresetButton.setEnabled(hasPresets);
    nextPresetButton.setEnabled(hasPresets);

    if (currentPresetFile != juce::File())
    {
        currentPresetLabel.setText(
            currentPresetFile.getFileNameWithoutExtension(),
            juce::dontSendNotification);
        currentPresetLabel.setTooltip(currentPresetFile.getFullPathName());
    }
    else
    {
        currentPresetLabel.setText("NO PRESET", juce::dontSendNotification);
        currentPresetLabel.setTooltip({});
    }
}

bool VortexAudioProcessorEditor::handlePresetCursorKey(int direction)
{
    auto& keyDown = direction < 0
        ? previousPresetKeyDown : nextPresetKeyDown;
    if (! keyDown)
        stepPreset(direction);
    keyDown = true;
    return true;
}

void VortexAudioProcessorEditor::stepPreset(int direction)
{
    const auto files = navigationPresetFiles();
    if (files.isEmpty())
    {
        information.setText(
            "PRESET NAVIGATION | No presets are available in the selected folder.",
            juce::dontSendNotification);
        updatePresetNavigationDisplay();
        return;
    }

    int currentIndex = files.indexOf(currentPresetFile);
    if (currentIndex < 0)
        currentIndex = direction >= 0 ? -1 : 0;
    const int nextIndex = (currentIndex + (direction >= 0 ? 1 : -1)
                           + files.size()) % files.size();
    loadPresetFile(files[nextIndex]);
}

void VortexAudioProcessorEditor::showPresetQuickMenu()
{
    const auto files = navigationPresetFiles();
    if (files.isEmpty())
    {
        information.setText(
            "PRESET MENU | No presets are available in the current folder.",
            juce::dontSendNotification);
        return;
    }

    const auto safeThis = juce::Component::SafePointer<
        VortexAudioProcessorEditor>(this);
    auto quickList = std::make_unique<PresetPopupList>(
        files, currentPresetFile, processor.componentPalette(),
        [safeThis](const juce::File& file)
        {
            if (auto* editor = safeThis.getComponent())
                editor->loadPresetFile(file);
        });

    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    menu.addCustomItem(1, std::move(quickList), nullptr, "Preset list");
    lookAndFeel.setPopupBorderColour(panelAccent(1));
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetComponent(&currentPresetLabel)
            .withTargetScreenArea(currentPresetLabel.getScreenBounds())
            .withPreferredPopupDirection(
                juce::PopupMenu::Options::PopupDirection::downwards)
            .withMinimumWidth(220)
            .withMaximumNumColumns(1));
}

int VortexAudioProcessorEditor::getNumRows()
{
    return (visiblePresetFiles.size() + 1) / 2;
}

void VortexAudioProcessorEditor::paintListBoxItem(
    int row, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    const int firstColumnWidth = width / 2;
    for (int column = 0; column < 2; ++column)
    {
        const int index = row * 2 + column;
        if (! juce::isPositiveAndBelow(index, visiblePresetFiles.size()))
            continue;

        const int cellX = column == 0 ? 0 : firstColumnWidth;
        const int cellWidth = column == 0
            ? firstColumnWidth : width - firstColumnWidth;
        const auto& file = visiblePresetFiles.getReference(index);
        const bool isSelected = rowIsSelected
                             && column == selectedPresetBrowserColumn;
        if (isSelected)
        {
            g.setColour(templateTheme::ink(*this, presetAccentColour).withAlpha(0.30f));
            g.fillRoundedRectangle(static_cast<float>(cellX + 2), 1.0f,
                                   static_cast<float>(cellWidth - 4),
                                   static_cast<float>(height - 2), 3.0f);
        }

        const bool isCurrent = file == currentPresetFile;
        const bool isFavourite = isPresetFavourite(file);
        g.setColour(isFavourite ? templateTheme::ink(*this, knobIndicatorColour)
                                : templateTheme::ink(*this, knobLabelColour).darker(0.25f));
        g.fillPath(makeStarPath({ static_cast<float>(cellX + 7),
                                 static_cast<float>(height) * 0.5f - 5.0f,
                                 10.0f, 10.0f }));
        g.setColour(isCurrent ? templateTheme::ink(*this, knobIndicatorColour) : templateTheme::ink(*this, knobValueColour));
        g.setFont(juce::Font(juce::FontOptions(
            11.0f, isCurrent ? juce::Font::bold : juce::Font::plain)));
        g.drawFittedText(file.getFileNameWithoutExtension(), cellX + 24, 0,
                         juce::jmax(0, cellWidth - 48), height,
                         juce::Justification::centredLeft, 1);
        if (isCurrent)
        {
            g.setColour(templateTheme::ink(*this, knobIndicatorColour));
            g.fillEllipse(static_cast<float>(cellX + cellWidth - 18),
                          static_cast<float>(height) * 0.5f - 3.0f,
                          6.0f, 6.0f);
        }
    }
}

void VortexAudioProcessorEditor::listBoxItemClicked(
    int row, const juce::MouseEvent& event)
{
    const int eventWidth = event.eventComponent != nullptr
        ? event.eventComponent->getWidth() : presetList.getWidth();
    const int clickedColumn = event.position.x
        >= static_cast<float>(eventWidth) * 0.5f ? 1 : 0;
    const int clickedIndex = row * 2 + clickedColumn;
    if (! juce::isPositiveAndBelow(clickedIndex, visiblePresetFiles.size()))
    {
        if (event.mods.isPopupMenu())
            showPresetContextMenu({}, event.getScreenPosition());
        return;
    }
    selectedPresetBrowserColumn = clickedColumn;
    presetList.repaintRow(row);
    const int index = row * 2 + selectedPresetBrowserColumn;
    if (! juce::isPositiveAndBelow(index, visiblePresetFiles.size()))
        return;

    const int firstColumnWidth = eventWidth / 2;
    const int cellX = selectedPresetBrowserColumn == 0
        ? 0 : firstColumnWidth;
    const float positionInCell = event.position.x
        - static_cast<float>(cellX);
    const auto file = visiblePresetFiles[index];
    if (event.mods.isPopupMenu())
    {
        showPresetContextMenu(file, event.getScreenPosition());
        return;
    }
    if (positionInCell >= 3.0f && positionInCell <= 22.0f)
    {
        togglePresetFavourite(file);
        return;
    }
    loadPresetFile(file);
}

void VortexAudioProcessorEditor::returnKeyPressed(int row)
{
    loadPresetAtBrowserCell(row, selectedPresetBrowserColumn);
}

void VortexAudioProcessorEditor::selectedRowsChanged(int row)
{
    if (row < 0)
        return;

    if (! juce::isPositiveAndBelow(
            row * 2 + selectedPresetBrowserColumn,
            visiblePresetFiles.size()))
        selectedPresetBrowserColumn = 0;

    presetList.repaintRow(row);
}

void VortexAudioProcessorEditor::loadPresetAtBrowserCell(
    int row, int column)
{
    const int index = row * 2 + juce::jlimit(0, 1, column);
    if (! juce::isPositiveAndBelow(index, visiblePresetFiles.size()))
        return;

    loadPresetFile(visiblePresetFiles[index]);
}

void VortexAudioProcessorEditor::loadPresetFile(const juce::File& file)
{
    const bool preserveMix = mixLockButton.getToggleState();
    const double mixToPreserve = lockedMixValue;
    const juce::ScopedValueSetter<bool> mixRestoreGuard(
        restoringLockedMix, preserveMix);
    const auto result = processor.loadPresetFromFile(file);
    if (result.failed())
    {
        information.setText("PRESET LOAD FAILED | " + result.getErrorMessage(),
                            juce::dontSendNotification);
        return;
    }

    if (preserveMix)
    {
        setParameterActualValue(
            processor.parameters.getParameter("mix"),
            static_cast<float>(mixToPreserve));
        lockedMixValue = mixToPreserve;
    }

    refreshLevelPins();
    currentPresetFile = file;
    selectedPresetFolder = file.getParentDirectory();
    if (presetBrowserOpen)
        refreshPresetList();
    else
        updatePresetNavigationDisplay();
    information.setText(
        "PRESET LOADED: " + file.getFileNameWithoutExtension()
            + "\nClick another preset to load it, or use the Save As... button to save a copy.",
        juce::dontSendNotification);
}

void VortexAudioProcessorEditor::saveCurrentPreset()
{
    if (currentPresetFile == juce::File())
    {
        showPresetSaveAs();
        return;
    }

    requestPresetSave(currentPresetFile, false);
}

void VortexAudioProcessorEditor::requestPresetSave(const juce::File& file, bool saveAs)
{
    if (closingEditor || presetOverwriteWindow != nullptr
        || presetDeleteWindow != nullptr)
        return;

    if (! file.existsAsFile())
    {
        writePresetFile(file, saveAs, false);
        return;
    }

    presetOverwriteWindow = std::make_unique<juce::AlertWindow>(
        "Overwrite Preset?",
        "Are you sure you want to overwrite the preset '" + file.getFileNameWithoutExtension()
            + "'?\n\nThe existing preset will be replaced with the current settings.",
        juce::AlertWindow::WarningIcon, this);
    presetOverwriteWindow->setLookAndFeel(&lookAndFeel);
    presetOverwriteWindow->addButton("Cancel", 0,
        juce::KeyPress(juce::KeyPress::escapeKey, 0, 0));
    presetOverwriteWindow->addButton("Overwrite", 1);

    const auto safeThis = juce::Component::SafePointer<
        VortexAudioProcessorEditor>(this);
    updateThemeDialogStacking();
    presetOverwriteWindow->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safeThis, file, saveAs](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->closingEditor
                    || editor->presetOverwriteWindow == nullptr)
                    return;

                editor->presetOverwriteWindow->setLookAndFeel(nullptr);
                editor->presetOverwriteWindow.reset();
                if (result == 1)
                    editor->writePresetFile(file, saveAs, true);
            }),
        false);
}

void VortexAudioProcessorEditor::writePresetFile(const juce::File& file, bool saveAs,
                                          bool overwriteConfirmed)
{
    // Recheck the destination before writing, in case a new file appeared.
    if (! overwriteConfirmed && file.existsAsFile())
    {
        requestPresetSave(file, saveAs);
        return;
    }

    const auto result = processor.savePresetToFile(file);
    if (result.failed())
    {
        information.setText("PRESET SAVE FAILED | " + result.getErrorMessage(),
                            juce::dontSendNotification);
        return;
    }

    if (saveAs)
    {
        currentPresetFile = file;
        selectedPresetFolder = file.getParentDirectory();
        rebuildPresetFolderTree();
    }
    else
    {
        refreshPresetList();
    }
    updatePresetNavigationDisplay();
    information.setText(
        juce::String(saveAs ? "PRESET SAVED AS: " : "PRESET SAVED: ")
            + file.getFileNameWithoutExtension()
            + (overwriteConfirmed
                ? "\nThe preset file has been overwritten with the latest settings."
                : "\nThe preset has been saved."),
        juce::dontSendNotification);
}

void VortexAudioProcessorEditor::showPresetSaveAs()
{
    if (closingEditor || presetChooserActive || presetOverwriteWindow != nullptr || presetDeleteWindow != nullptr) return;
    const auto root = VortexAudioProcessor::getPresetsDirectory();
    root.createDirectory();
    auto destinationFolder = selectedPresetFolder;
    if (! destinationFolder.isDirectory()
        || (destinationFolder != root
            && ! destinationFolder.isAChildOf(root)))
        destinationFolder = root;

    const auto suggestedName = currentPresetFile == juce::File()
        ? juce::String("New Preset")
        : currentPresetFile.getFileNameWithoutExtension();
    const auto suggestedFile = destinationFolder.getChildFile(
        suggestedName + presetFileExtension);
    presetChooserActive = true;
    updateThemeDialogStacking();
    presetFileChooser = std::make_unique<juce::FileChooser>(
        "Save Vortex Preset As", suggestedFile,
        "*" + juce::String(presetFileExtension), true, false, this);
    const auto safeThis = juce::Component::SafePointer<
        VortexAudioProcessorEditor>(this);
    presetFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles,
        [safeThis](const juce::FileChooser& chooser)
        {
            auto* editor = safeThis.getComponent();
            if (editor == nullptr || editor->closingEditor)
                return;

            editor->presetChooserActive = false;
            editor->updateThemeDialogStacking();
            auto file = chooser.getResult();
            if (file == juce::File())
                return;
            if (! file.hasFileExtension(presetFileExtension))
                file = file.withFileExtension(presetFileExtension);

            const auto rootDirectory =
                VortexAudioProcessor::getPresetsDirectory();
            const auto parentDirectory = file.getParentDirectory();
            if (parentDirectory != rootDirectory
                && ! parentDirectory.isAChildOf(rootDirectory))
            {
                editor->information.setText(
                    "PRESET SAVE FAILED | Presets must be saved inside the Vortex Presets folder.",
                    juce::dontSendNotification);
                return;
            }

            editor->requestPresetSave(file, true);
        });
}

void VortexAudioProcessorEditor::paint(juce::Graphics& g)
{
    const int designHeight = activeDesignHeight();
    g.fillAll(templateTheme::ink(*this, juce::Colour(0xff1b2026)));
    const float scale = juce::jmin(
        static_cast<float>(getWidth()) / static_cast<float>(designWidth),
        static_cast<float>(getHeight()) / static_cast<float>(designHeight));
    const float offsetX = 0.5f * (static_cast<float>(getWidth())
        - static_cast<float>(designWidth) * scale);
    const float offsetY = 0.5f * (static_cast<float>(getHeight())
        - static_cast<float>(designHeight) * scale);
    g.saveState();
    g.addTransform(
        juce::AffineTransform::scale(scale).translated(offsetX, offsetY));

    paintPanelSurround(g, { 8.0f, 52.0f, static_cast<float>(designWidth - 16), 216.0f }, 0.0f);

    const auto drawControlPanel = [this, &g](float x, float y,
                                       float width, float height)
    {
        // Keep every effect/control surface entirely opaque.
        g.setColour(templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground));
        g.fillRoundedRectangle(x, y, width, height, 8.0f);
        g.setColour(templateTheme::ink(*this, knobTrackColour));
        g.drawRoundedRectangle(x, y, width, height, 8.0f, 1.0f);
    };

    if (presetBrowserOpen)
    {
        drawControlPanel(18.0f, 62.0f, 890.0f, 196.0f);
        g.setColour(templateTheme::ink(*this, knobTrackColour));
        g.drawLine(288.0f, 70.0f, 288.0f, 250.0f, 1.0f);
    }
    else if (effectPage == 0)
    {
        // All four panels keep the exact v0.1.13 size and knob positions.
        drawControlPanel(18.0f, 62.0f, 407.0f, 82.0f);
        drawControlPanel(429.0f, 62.0f, 409.0f, 82.0f);
        drawControlPanel(18.0f, 148.0f, 407.0f, 82.0f);
        drawControlPanel(429.0f, 148.0f, 409.0f, 82.0f);
        drawControlPanel(842.0f, 62.0f, 66.0f, 170.0f);
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.setColour(templateTheme::ink(*this, effectHeaderColours[0]));
        g.drawText("CHORUS", 49, 63, 47, 13, juce::Justification::centredLeft);
        g.setColour(templateTheme::ink(*this, effectHeaderColours[1]));
        g.drawText("PHASER", 462, 63, 92, 13, juce::Justification::centredLeft);
        g.setColour(templateTheme::ink(*this, effectHeaderColours[2]));
        g.drawText("DOUBLER", 49, 149, 98, 13, juce::Justification::centredLeft);
        g.setColour(templateTheme::ink(*this, effectHeaderColours[3]));
        g.drawText("FLANGER", 462, 149, 92, 13,
                   juce::Justification::centredLeft);

        // Grey is the fixed scale, red the modulated range. Chorus renders
        // one dot per active voice below; the other guides retain two dots.
        const auto drawSweepGuide = [this, &g](const std::array<float, 4>& display,
                                        bool active,
                                        float x, float y, float width,
                                        float domainMin, float domainMax,
                                        int scaleMode,
                                        bool drawPairMarkers = true)
        {
            const auto toBar = [=](float value)
            {
                value = juce::jlimit(domainMin, domainMax, value);
                float fraction = 0.0f;
                if (scaleMode == 1) // logarithmic frequency
                    fraction = std::log2(value / domainMin)
                        / std::log2(domainMax / domainMin);
                else if (scaleMode == 2) // log1p delay: fine at low ms values
                    fraction = std::log1p(value) / std::log1p(domainMax);
                else
                    fraction = (value - domainMin) / (domainMax - domainMin);
                return x + width * juce::jlimit(0.0f, 1.0f, fraction);
            };
            const float low = juce::jmax(domainMin, display[2]);
            const float high = juce::jmax(low, display[3]);
            g.setColour(active ? templateTheme::ink(*this, juce::Colour(0xff3c4650))
                               : templateTheme::ink(*this, juce::Colour(0xff353a3f)));
            g.drawLine(x, y, x + width, y, 3.0f);
            if (! active)
                return; // No red range or moving markers while bypassed.
            g.setColour(templateTheme::ink(*this, juce::Colour(0xffc63b3b)));
            g.drawLine(toBar(low), y, toBar(high), y, 4.0f);
            if (drawPairMarkers)
            {
                g.setColour(templateTheme::ink(*this, juce::Colour(0xffff8e76)));
                g.fillEllipse(toBar(display[0]) - 3.0f, y - 3.0f, 6.0f, 6.0f);
                g.setColour(templateTheme::ink(*this, juce::Colour(0xfff4d577)));
                g.fillEllipse(toBar(display[1]) - 2.5f, y - 2.5f, 5.0f, 5.0f);
            }
        };
        drawSweepGuide(processor.getChorusSweepDisplay(),
                       effectPanelEnabled[0], 155.0f, 69.5f, 250.0f,
                       0.0f, 115.0f, 0, false);
        if (effectPanelEnabled[0])
        {
            const auto positions = processor.getChorusVoiceDisplayMs();
            const int voices = juce::jlimit(0, 8,
                processor.getChorusDisplayVoiceCount());
            for (int voice = 0; voice < voices; ++voice)
            {
                const float delayMs = juce::jlimit(0.0f, 115.0f,
                    positions[static_cast<size_t>(voice)]);
                const float dotX = 155.0f + 250.0f * (delayMs / 115.0f);
                // Slight alternating Y offsets help separate overlapping
                // voices, without altering their actual X delay positions.
                const float dotY = 69.5f + (voice % 2 == 0 ? -1.6f : 1.6f);
                g.setColour(voice % 2 == 0 ? templateTheme::ink(*this, juce::Colour(0xffff8e76))
                                          : templateTheme::ink(*this, juce::Colour(0xfff4d577)));
                g.fillEllipse(dotX - 2.6f, dotY - 2.6f, 5.2f, 5.2f);
            }
        }
        auto phaserGuide = processor.getPhaserSweepDisplay();
        if (phaserGuide[2] <= 0.0f) // Before the first audio block
        {
            const auto* centre = processor.parameters.getRawParameterValue(
                "phaserCenter");
            const float fallbackHz = centre != nullptr ? centre->load() : 680.0f;
            phaserGuide = { fallbackHz, fallbackHz, fallbackHz, fallbackHz };
        }
        drawSweepGuide(phaserGuide,
                       effectPanelEnabled[1], 565.0f, 69.5f, 252.0f, 25.0f, 12000.0f, 1);
        drawSweepGuide(processor.getDoublerSweepDisplay(),
                       effectPanelEnabled[3], 155.0f, 155.5f, 250.0f, 0.0f, 1350.0f, 2);
        drawSweepGuide(processor.getFlangerSweepDisplay(),
                       effectPanelEnabled[2], 565.0f, 155.5f, 252.0f, 0.0f, 18.0f, 0);
    }

    if (!presetBrowserOpen && effectPage != 0)
    {
        drawControlPanel(842.0f, 62.0f, 66.0f, 170.0f);
        for (int slot=0; slot<4; ++slot)
        {
            const int e=(effectPage-1)*4+slot;
            if (e >= vortex::expansion::engineCount) continue;
            const float x=slot%2==0?18.0f:429.0f, y=slot<2?62.0f:148.0f;
            if(e==8) drawControlPanel(x,y,407.0f,170.0f);
            else drawControlPanel(x,y,slot%2==0?407.0f:409.0f,82.0f);
            g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            g.setColour(templateTheme::ink(*this,effectHeaderColours[static_cast<size_t>(slot)]));
            g.drawText(juce::String(vortex::expansion::engines[static_cast<size_t>(e)].name).toUpperCase(),
                juce::roundToInt(x)+31,juce::roundToInt(y)+1,104,13,juce::Justification::centredLeft);
            const float bx=x+137.0f, by=y+7.5f, bw=250.0f;
            const auto display=processor.getExpansionGuide(e);
            g.setColour(templateTheme::ink(*this,juce::Colour(0xff3c4650)));
            g.drawLine(bx,by,bx+bw,by,3.0f);
            if (display.count>0)
            {
                g.setColour(templateTheme::ink(*this,juce::Colour(0xffc63b3b)));
                g.drawLine(bx+bw*juce::jlimit(0.0f,1.0f,display.low),by,bx+bw*juce::jlimit(0.0f,1.0f,display.high),by,4.0f);
                for(int i=0;i<juce::jlimit(0,8,display.count);++i)
                {
                    const float px=bx+bw*juce::jlimit(0.0f,1.0f,display.position[static_cast<size_t>(i)]);
                    const float py=by+(i%2==0?-1.6f:1.6f);
                    g.setColour(templateTheme::ink(*this,juce::Colour(i%2==0?0xffff8e76:0xfff4d577)));
                    g.fillEllipse(px-2.6f,py-2.6f,5.2f,5.2f);
                }
            }
        }
        if(effectPage==3)
        {
            drawControlPanel(429.0f,62.0f,409.0f,170.0f);
            g.setFont(juce::FontOptions(10.0f,juce::Font::bold));
            g.setColour(templateTheme::ink(*this,knobLabelColour));
            g.drawText("FX MIX",440,63,387,13,juce::Justification::centred);
        }
    }

    const juce::Rectangle<float> typeStrip(
        18.0f, 53.0f, static_cast<float>(designWidth - 36), 7.0f);
    templateTheme::paintColourBar(g, typeStrip, processor.componentPalette());

    if (logoDrawable != nullptr)
        logoDrawable->drawWithin(
            g, juce::Rectangle<float>(22.0f, 5.0f, 170.0f, 43.0f),
            juce::RectanglePlacement::xLeft
                | juce::RectanglePlacement::yMid
                | juce::RectanglePlacement::onlyReduceInSize,
            1.0f);
    g.restoreState();
}

void VortexAudioProcessorEditor::resized()
{
    const int designHeight = activeDesignHeight();
    content.setTransform(juce::AffineTransform());
    content.setBounds(0, 0, designWidth, designHeight);
    const float scale = juce::jmin(
        static_cast<float>(getWidth()) / static_cast<float>(designWidth),
        static_cast<float>(getHeight()) / static_cast<float>(designHeight));
    const float offsetX = 0.5f * (static_cast<float>(getWidth())
        - static_cast<float>(designWidth) * scale);
    const float offsetY = 0.5f * (static_cast<float>(getHeight())
        - static_cast<float>(designHeight) * scale);
    content.setTransform(
        juce::AffineTransform::scale(scale).translated(offsetX, offsetY));
    if (componentThemeEditor != nullptr) componentThemeEditor->setZoomScale(scale);

    constexpr int knobWidth = 60;
    constexpr int labelWidth = 70;
    const auto placeDial = [knobWidth, labelWidth](
        Dial* dial, int knobX, int labelY)
    {
        if (dial == nullptr)
            return;
        dial->label.setBounds(
            knobX - (labelWidth - knobWidth) / 2,
            labelY, labelWidth, 13);
        dial->slider.setBounds(knobX, labelY + 13, knobWidth, 57);
    };

    // Uniform knob dimensions and aligned rows for all four effect panels.
    // All sweep guides sit beside their section headings, not above knobs.
    const auto placeEffectDial = [](Dial* dial, int centreX, int labelY)
    {
        if (dial == nullptr) return;
        constexpr int width = 55;
        constexpr int captionWidth = 58;
        dial->label.setBounds(centreX - captionWidth / 2, labelY, captionWidth, 12);
        dial->slider.setBounds(centreX - width / 2, labelY + 12, width, 48);
        dial->label.setFont(juce::Font(juce::FontOptions(
            10.5f, juce::Font::bold)));
        const auto font=dial->label.getFont();
        const auto caption=dial->label.getText();
        const float available=static_cast<float>(captionWidth)-juce::GlyphArrangement::getStringWidth(font,":: ")-3.0f;
        if (juce::GlyphArrangement::getStringWidth(font,caption)>available)
        {
            static const std::array<std::pair<const char*,const char*>,14> shortNames {{
                {"VOICES","VOIC"},{"STAGES","STGS"},{"DETUNE","DET"},{"TIMING","TIME"},
                {"OFFSET","OFFS"},{"STEREO","STER"},{"CENTRE","CTR"},{"SPREAD","SPRD"},
                {"ACCEL","ACCL"},{"WIDTH","WID"},{"DEPTH","DEP"},{"PHASE","PHS"},
                {"TIGHT","TGHT"},{"DELAY","DLY"}
            }};
            for (const auto& entry:shortNames)
                if (caption==entry.first) {dial->label.setText(entry.second,juce::dontSendNotification);break;}
        }
    };
    // Shared layout: RATE, DEPTH, FEEDBK; stereo in slot 4,
    // VOICES/STAGES in slot 5, WAVE last. Only positions change.
    const std::array<Dial*, 7> chorusDials {
        effectDials[0], effectDials[1], effectDials[4], effectDials[5],
        effectDials[3], effectDials[2], effectDials[24] };
    for (size_t i = 0; i < chorusDials.size(); ++i)
        placeEffectDial(chorusDials[i], 47 + 58 * static_cast<int>(i), 82);
    // Phaser: keep FEEDBK third and move SPREAD/STAGES into slots 4/5.
    const std::array<Dial*, 7> phaserDials {
        effectDials[6], effectDials[7], phaserDetailDials[0], phaserDetailDials[1],
        effectDials[8], effectDials[19], effectDials[25] };
    for (size_t i = 0; i < phaserDials.size(); ++i)
        placeEffectDial(phaserDials[i], 459 + 58 * static_cast<int>(i), 82);
    // Flanger retains RATE/DEPTH/FEEDBK/PHASE/OFFSET; TONE precedes WAVE.
    const std::array<Dial*, 7> flangerDials {
        effectDials[9], effectDials[10], effectDials[11],
        effectDials[20], effectDials[21], effectDials[23], effectDials[22] };
    for (size_t i = 0; i < flangerDials.size(); ++i)
        placeEffectDial(flangerDials[i], 459 + 58 * static_cast<int>(i), 168);
    // Place Doubler RATE and DEPTH first, matching the other three engines.
    // Reposition existing dials only; parameter IDs and sequencer targets stay
    // attached to their original controls.
    const std::array<Dial*, 7> doublerDials {
        effectDials[15], effectDials[16], effectDials[12], effectDials[14],
        effectDials[18], effectDials[13], effectDials[17] };
    for (size_t i = 0; i < doublerDials.size(); ++i)
        placeEffectDial(doublerDials[i], 47 + 58 * static_cast<int>(i), 168);
    // Match the LED inset to the panel borders: 3 px from top and left.
    effectEnabledButtons[0].setBounds(21, 65, 17, 17);
    chorusModeButtons[0].setBounds(98, 61, 18, 18);
    chorusModeButtons[1].setBounds(118, 61, 18, 18);
    effectEnabledButtons[1].setBounds(432, 65, 17, 17);
    effectEnabledButtons[2].setBounds(432, 151, 17, 17);
    effectEnabledButtons[3].setBounds(21, 151, 17, 17);
    // Transparent guide hover zones follow the painted header bars exactly.
    // No change to the bar geometry or effect panel height.
    sweepGuideHotspots[0].setBounds(155, 61, 250, 17);
    sweepGuideHotspots[1].setBounds(565, 61, 252, 17);
    sweepGuideHotspots[2].setBounds(155, 147, 250, 17);
    sweepGuideHotspots[3].setBounds(565, 147, 252, 17);
    for (size_t e=0; e<expansionDials.size(); ++e)
    {
        const int slot=static_cast<int>(e % 4);
        const int x=slot%2==0?18:429, y=slot<2?62:148;
        expansionPower[e].setBounds(x+3,y+3,17,17);
        expansionGuideHotspots[e].setBounds(x+137,y-1,250,17);
        // Six non-level controls, centred evenly across each standard-width panel.
        for (size_t c=0; c+1<expansionDials[e].size(); ++c)
            placeEffectDial(expansionDials[e][c],x+36+67*static_cast<int>(c),e==8?168:y+20);
    }
    if(pumperGraph!=nullptr) pumperGraph->setBounds(29,82,385,78);
    // Reserve a small non-overlapping LED hit area on the left of each knob.
    const auto placeMixDial=[&](Dial* dial,int index)
    {
        const int centre=index<7?457+56*index:485+56*(index-7);
        const int y = index<7?82:168;
        placeEffectDial(dial,centre+7,y);
        dial->label.setBounds(centre-20,y,54,12);
        dial->slider.setBounds(centre-14,y+12,42,48);
        levelPinButtons[static_cast<size_t>(index)].setBounds(centre-25,y+21,14,14);
    };
    for(size_t i=0;i<effectLevelDials.size();++i)
        placeMixDial(effectLevelDials[i],static_cast<int>(i));
    for(size_t e=0;e<expansionDials.size();++e)
        placeMixDial(expansionDials[e].back(),4+static_cast<int>(e));
    layoutLevelPins();
    // SVG viewBox is 615:158, so at 43 px tall its visible width is 167 px.
    logoHotspot.setBounds(22, 5, 170, 43);
    placeDial(mixDial, 845, 67);
    placeDial(outputDial, 845, 154);

    dca::sharedHeader::layout(currentPresetLabel, previousPresetButton,
        nextPresetButton, presetBrowserButton, componentThemeButton,
        bypassButton, versionLabel,
        themeDial != nullptr ? &themeDial->label : nullptr,
        themeDial != nullptr ? &themeDial->slider : nullptr,
        browserMixDial != nullptr ? &browserMixDial->label : nullptr,
        browserMixDial != nullptr ? &browserMixDial->slider : nullptr);
    mixLockButton.setBounds(891, 66, 14, 14);

    presetFolderLabel.setBounds(28, 66, 252, 14);
    presetListLabel.setBounds(298, 66, 544, 14);
    presetFolderTree.setBounds(26, 82, 256, 168);
    presetList.setBounds(296, 82, 548, 168);
    presetSaveButton.setBounds(870, 85, 26, 26);
    presetSaveAsButton.setBounds(870, 130, 26, 26);
    presetOpenFolderButton.setBounds(870, 175, 26, 26);

    information.setBounds(25, 236, 676, 28);
    // FX selector remains beside the logo; all level controls are now on page 4.
    // Shared Template geometry: 10px LED, 9px option font, 10.5px heading,
    // 18px row height. Two equal columns, one-based page numbers, row-major order.
    effectPageHeading.setBounds(224,0,60,dca::compactRadio::headingHeight);
    for (size_t i=0; i<effectPageButtons.size(); ++i)
        effectPageButtons[i].setBounds(220+40*static_cast<int>(i%2),
            13+dca::compactRadio::rowPitch*static_cast<int>(i/2),32,dca::compactRadio::rowHeight);
    midiLearnButton.setBounds(790, 236, 26, 26);
    randomButton.setBounds(826, 236, 26, 26);
    sequencerButton.setBounds(presetBrowserOpen ? 855 : 862,
                              presetBrowserOpen ? 220 : 236,
                              46, 26);
    sequencerPowerButton.setBounds(2, 3, 16, 20);
    for (auto& panel : sequencerPanels)
        if (panel != nullptr) panel->setBounds(
            8, collapsedDesignHeight, designWidth - 16,
            expandedDesignHeight - collapsedDesignHeight - 8);

    if (midiLearnOverlay != nullptr)
    {
        midiLearnOverlay->setBounds(content.getLocalBounds());
        if (midiLearnOverlay->isVisible()) midiLearnOverlay->refresh();
    }

    if (isShowing() && ! presetBrowserOpen
        && getWidth() != observedEditorWidth)
    {
        const int scalePercent = juce::jlimit(
            75, 300, juce::roundToInt(
                100.0f * static_cast<float>(getWidth())
                    / static_cast<float>(designWidth)));
        information.setText(
            "GUI ZOOM: " + juce::String(scalePercent) + "%\n"
                + juce::String(getWidth()) + " x "
                + juce::String(getHeight()) + " px",
            juce::dontSendNotification);
    }
    updateZoomTooltip();
}

void VortexAudioProcessorEditor::updateGuiTick()
{
    restoreLowerPanelView();
    processor.serviceComponentTheme();
    if (observedThemeRevision != processor.componentThemeRevision())
    {
        refreshComponentTheme();
        if (componentThemeEditor != nullptr) componentThemeEditor->refresh(true);
    }

    updateThemeDialogStacking();
    // A project can also restore its instance UI state with the editor open.
    // Refresh the radio group and panels without writing the value back.
    const int requestedPage = processor.getInstanceEffectPage();
    if (requestedPage != effectPage)
        setEffectPage(requestedPage, false);
    if (displayedLevelPins != processor.getLevelPins()) refreshLevelPins();
    if (midiLearnOverlay != nullptr && midiLearnOverlay->isVisible())
        midiLearnOverlay->refresh();
    const bool leftKeyDown = isShowing()
        && juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::leftKey);
    const bool rightKeyDown = isShowing()
        && juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::rightKey);
    if (leftKeyDown && ! previousPresetKeyDown)
        stepPreset(-1);
    if (rightKeyDown && ! nextPresetKeyDown)
        stepPreset(1);
    previousPresetKeyDown = leftKeyDown;
    nextPresetKeyDown = rightKeyDown;

    updateEffectBypassAppearance();
    updateSequencerTargetHighlights();
    if (sequencerOpen && sequencerPanel != nullptr)
        sequencerPanel->timerTick();
    updateAnimatedParameterDisplays();
    if(pumperGraph!=nullptr && pumperGraph->isVisible()) pumperGraph->repaint();
    if (! presetBrowserOpen)
    {
        // Convert design-space bounds to actual zoom-space coordinates.
        const float scale = juce::jmin(
            static_cast<float>(getWidth()) / designWidth,
            static_cast<float>(getHeight()) / activeDesignHeight());
        const float offsetX = 0.5f * (getWidth() - designWidth * scale);
        const float offsetY = 0.5f * (getHeight() - activeDesignHeight() * scale);
        for (const float headerY : { 62.0f, 148.0f })
            repaint(juce::Rectangle<int>(
                juce::roundToInt(offsetX + 18.0f * scale),
                juce::roundToInt(offsetY + headerY * scale),
                juce::roundToInt(820.0f * scale) + 2,
                juce::roundToInt(19.0f * scale) + 2));
    }
    const auto processorPresetFile = processor.getCurrentPresetFile();
    if (processorPresetFile != currentPresetFile)
    {
        const auto root = VortexAudioProcessor::getPresetsDirectory();
        const auto parent = processorPresetFile.getParentDirectory();
        if (processorPresetFile != juce::File()
            && (parent == root || parent.isAChildOf(root)))
        {
            currentPresetFile = processorPresetFile;
            selectedPresetFolder = parent;
        }
        else
            currentPresetFile = juce::File();
        if (presetBrowserOpen)
            rebuildPresetFolderTree();
        else
            updatePresetNavigationDisplay();
    }

    const int requestedZoom = processor.getInstanceZoom();
    if (requestedZoom >= 75 && requestedZoom <= 300
        && requestedZoom != lastInstanceZoomSeen)
    {
        applyZoom(requestedZoom);
        observedEditorWidth = getWidth();
    }
    const int currentWidth = getWidth();
    if (currentWidth != observedEditorWidth)
    {
        observedEditorWidth = currentWidth;
        processor.setInstanceZoom(juce::jlimit(75, 300, juce::roundToInt(
            100.0f * static_cast<float>(currentWidth) / designWidth)));
        lastInstanceZoomSeen = processor.getInstanceZoom();
        stableSettingsTicks = 0;
        settingsDirty = true;
    }
    else if (settingsDirty && ++stableSettingsTicks >= 5)
    {
        saveInterfaceSettings();
        stableSettingsTicks = 0;
        settingsDirty = false;
    }
}

void VortexAudioProcessorEditor::saveInterfaceSettings(bool setGlobalZoom) const
{
    const auto directory = VortexAudioProcessor::getSettingsDirectory();
    if (! directory.isDirectory() && directory.createDirectory().failed())
        return;
    // Preserve the current on-disk global default during ordinary resizing,
    // theme edits and shutdown. Only the explicit popup action can change it.
    const int scalePercent = setGlobalZoom ? defaultZoomPercent
                                           : loadInterfaceSettings().scalePercent;
    juce::String text;
    text << "; Vortex interface settings\r\n"
         << "[GUI]\r\n"
         << "ScalePercent=" << scalePercent << "\r\n"
         << "SequencerOpen=" << (sequencerOpen ? 1 : 0) << "\r\n"
         << "SequencerAnimate="
         << (sequencerPanel != nullptr && sequencerPanel->getAnimate()
                 ? 1 : 0)
         << "\r\n";
    directory.getChildFile("Settings.ini").replaceWithText(text);
}



