#include "PresetBar.h"

namespace hondo::gui
{

PresetBar::IconButton::IconButton (Icon i, const juce::String& title, const juce::String& tooltip) : juce::Button (title), icon (i)
{
    setTooltip (tooltip);
    setWantsKeyboardFocus (false);
}

void PresetBar::IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    juce::Path p;

    if (icon == Icon::reset)
    {
        // Open circular arrow
        p.addCentredArc (c.x, c.y, 6.0f, 6.0f, 0.0f, 0.75f, 5.6f, true);
        p.startNewSubPath (c.x + 0.4f, c.y - 7.6f);
        p.lineTo (c.x + 4.4f, c.y - 4.4f);
        p.lineTo (c.x + 0.6f, c.y - 1.2f);
    }
    else
    {
        const float d = icon == Icon::previous ? -1.0f : 1.0f;
        p.startNewSubPath (c.x - 2.5f * d, c.y - 5.0f);
        p.lineTo (c.x + 2.5f * d, c.y);
        p.lineTo (c.x - 2.5f * d, c.y + 5.0f);
    }

    g.setColour (down ? Palette::amber : over ? Palette::ivory : Palette::ivoryDim);
    g.strokePath (p, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

PresetBar::NameButton::NameButton() : juce::Button ("Preset")
{
    setTooltip (juce::String::fromUTF8 ("Presets y tama\xc3\xb1o de la ventana"));
    setWantsKeyboardFocus (false);
}

void PresetBar::NameButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto area = getLocalBounds().toFloat().reduced (0.0f, 6.0f);
    g.setColour (Palette::glass.interpolatedWith (Palette::plateBottom, over ? 0.55f : 0.0f));
    g.fillRoundedRectangle (area, 3.0f);

    juce::Path arrow;
    const auto a = area.removeFromRight (24.0f).getCentre();
    arrow.startNewSubPath (a.x - 3.5f, a.y - 1.8f);
    arrow.lineTo (a.x, a.y + 1.8f);
    arrow.lineTo (a.x + 3.5f, a.y - 1.8f);
    g.setColour (Palette::ivoryDim);
    g.strokePath (arrow, juce::PathStrokeType (1.5f));

    g.setColour (Palette::ivory);
    g.setFont (font (15.0f, Weight::medium));
    g.drawText (text, area.withTrimmedLeft (10.0f), juce::Justification::centredLeft, true);
}

PresetBar::ABButton::ABButton() : juce::Button ("A/B")
{
    setTooltip (juce::String::fromUTF8 ("Compara dos ajustes. Clic para cambiar entre A y B; clic derecho para copiar el actual en el otro."));
    setWantsKeyboardFocus (false);
}

void PresetBar::ABButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto area = getLocalBounds().toFloat().reduced (0.0f, 6.0f);
    g.setColour (Palette::glass);
    g.fillRoundedRectangle (area, 3.0f);
    g.setFont (font (15.0f, Weight::semiBold));

    for (const bool b : { false, true })
    {
        const auto half = b ? area.withTrimmedLeft (area.getWidth() * 0.5f) : area.withTrimmedRight (area.getWidth() * 0.5f);
        const bool active = b == showingB;

        if (active)
        {
            g.setColour (Palette::plateTop.brighter (over ? 0.25f : 0.12f));
            g.fillRoundedRectangle (half.reduced (2.0f), 2.0f);
        }

        g.setColour (active ? Palette::ivory : Palette::ivoryDim);
        g.drawText (b ? "B" : "A", half, juce::Justification::centred, false);
    }
}

PresetBar::PowerButton::PowerButton() : juce::Button ("Bypass")
{
    setClickingTogglesState (true);
    setTooltip (juce::String::fromUTF8 ("Encendido: Hondo procesa. Apagado: la se\xc3\xb1""al original, sin salto de tiempo, para comparar."));
    setWantsKeyboardFocus (false);
}

void PresetBar::PowerButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const bool on = ! getToggleState();
    juce::Path p;
    p.addCentredArc (c.x, c.y + 0.5f, 6.5f, 6.5f, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
    p.startNewSubPath (c.x, c.y - 7.5f);
    p.lineTo (c.x, c.y - 0.5f);
    g.setColour (on ? Palette::citron : over ? Palette::ivory : Palette::ivoryDim);
    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
PresetBar::PresetBar (PresetManager& p)
    : presets (p),
      previous (IconButton::Icon::previous, "Preset anterior", "Preset anterior"),
      next     (IconButton::Icon::next, "Preset siguiente", "Preset siguiente"),
      reset    (IconButton::Icon::reset, "Restablecer", juce::String::fromUTF8 ("Volver a la configuraci\xc3\xb3n predeterminada"))
{
    for (auto* c : std::initializer_list<juce::Component*> { &previous, &next, &reset, &name, &ab, &power })
        addAndMakeVisible (c);

    previous.onClick = [this] { presets.step (-1); refresh(); };
    next.onClick     = [this] { presets.step (1);  refresh(); };
    reset.onClick    = [this] { presets.loadDefault(); refresh(); };
    name.onClick     = [this] { showMenu(); };
    ab.onClick       = [this] { if (juce::ModifierKeys::currentModifiers.isPopupMenu()) presets.copyToOther(); else presets.toggleAB(); refresh(); };
    refresh();
}

PresetBar::~PresetBar() = default;

void PresetBar::refresh()
{
    const auto text = presets.getCurrentName() + (presets.isModified() ? " *" : "");

    if (name.text != text)
    {
        name.text = text;
        name.repaint();
    }

    if (ab.showingB != presets.isShowingB())
    {
        ab.showingB = presets.isShowingB();
        ab.repaint();
    }
}

void PresetBar::paint (juce::Graphics& g)
{
    g.fillAll (Palette::header);
    g.setColour (Palette::ivory);
    g.setFont (font (21.0f, Weight::semiBold));
    g.drawText ("Hondo", getLocalBounds().withTrimmedLeft (46), juce::Justification::centredLeft, false);
}

void PresetBar::resized()
{
    auto area = getLocalBounds().withTrimmedRight (12);
    power.setBounds (12, 0, 30, getHeight());
    reset.setBounds (area.removeFromRight (30));
    area.removeFromRight (4);
    ab.setBounds (area.removeFromRight (56));
    area.removeFromRight (10);
    next.setBounds (area.removeFromRight (26));
    name.setBounds (area.removeFromRight (190));
    previous.setBounds (area.removeFromRight (26));
}

void PresetBar::showMenu()
{
    juce::Component::SafePointer<PresetBar> safe (this);
    const auto action = [safe] (std::function<void (PresetBar&)> f)
    {
        return [safe, f] { if (safe != nullptr) { f (*safe); safe->refresh(); } };
    };

    const auto current = presets.getCurrentName();
    const bool isUser  = presets.isCurrentUserPreset();

    juce::PopupMenu menu;
    menu.addItem (PresetManager::defaultName, true, ! isUser && current == PresetManager::defaultName,
                  action ([] (PresetBar& b) { b.presets.loadDefault(); }));

    menu.addSectionHeader ("Presets iniciales");
    const auto& factory = PresetManager::getFactoryPresets();
    for (int i = 0; i < (int) factory.size(); ++i)
        menu.addItem (factory[(size_t) i].name, true, ! isUser && current == factory[(size_t) i].name,
                      action ([i] (PresetBar& b) { b.presets.loadFactory (i); }));

    const auto users = presets.getUserPresetNames();
    if (! users.isEmpty())
    {
        menu.addSectionHeader ("Tus presets");
        for (const auto& user : users)
            menu.addItem (user, true, isUser && current == user,
                          action ([user] (PresetBar& b) { if (! b.presets.loadUser (user)) b.reportProblem ("No se ha podido leer el preset \"" + user + "\"."); }));
    }

    menu.addSeparator();
    menu.addItem ("Guardar preset...", action ([] (PresetBar& b) { b.askForName(); }));
    if (isUser)
        menu.addItem ("Mover \"" + current + "\" a la papelera", action ([current] (PresetBar& b) { b.presets.deleteUser (current); }));

    menu.addItem (presets.isShowingB() ? "Copiar B en A" : "Copiar A en B", action ([] (PresetBar& b) { b.presets.copyToOther(); }));

    juce::PopupMenu sizes;
    for (const int percent : { 75, 100, 125, 150, 200 })
        sizes.addItem (juce::String (percent) + " %", true, getScale != nullptr && juce::roundToInt (getScale() * 100.0f) == percent,
                       action ([percent] (PresetBar& b) { if (b.onScaleChosen) b.onScaleChosen ((float) percent / 100.0f); }));
    menu.addSubMenu (juce::String::fromUTF8 ("Tama\xc3\xb1o"), sizes);

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name).withMinimumWidth (name.getWidth()));
}

void PresetBar::askForName()
{
    dialog = std::make_unique<juce::AlertWindow> ("Guardar preset", "Nombre del preset:", juce::MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&getLookAndFeel());
    dialog->addTextEditor ("name", presets.isCurrentUserPreset() ? presets.getCurrentName() : juce::String());
    dialog->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PresetBar> safe (this);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr)
            return;

        const auto text = safe->dialog->getTextEditorContents ("name");
        safe->dialog.reset();

        if (result == 1)
            safe->save (text);
    }));
}

void PresetBar::save (const juce::String& presetName)
{
    juce::Component::SafePointer<PresetBar> safe (this);
    const auto write = [safe, presetName]
    {
        if (safe == nullptr)
            return;

        if (const auto saved = safe->presets.saveUser (presetName); saved.failed())
            safe->reportProblem (saved.getErrorMessage());

        safe->refresh();
    };

    const bool updatesCurrent = presets.isCurrentUserPreset() && presets.getCurrentName().equalsIgnoreCase (presetName.trim());

    if (updatesCurrent || ! presets.getUserPresetNames().contains (presetName.trim(), true))
    {
        write();
        return;
    }

    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withTitle ("Guardar preset")
                                      .withMessage (juce::String::fromUTF8 ("Ya tienes un preset llamado \"") + presetName.trim() + "\".")
                                      .withButton ("Reemplazar", 1)
                                      .withButton ("Cancelar", 0)
                                      .withAssociatedComponent (this),
                                  [write] (int result) { if (result == 1) write(); });
}

void PresetBar::reportProblem (const juce::String& message)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOk (juce::MessageBoxIconType::WarningIcon, "Hondo", message, {}, this), nullptr);
}

} // namespace hondo::gui
