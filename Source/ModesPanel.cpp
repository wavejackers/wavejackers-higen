#include "ModesPanel.h"
using namespace juce;

ModesPanel::ModesPanel (HitGenProcessor& p, hgui::LookAndFeel& l) : proc (p), lnf (l)
{
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    setWantsKeyboardFocus (true);
    for (int s = 0; s < HitGenProcessor::kNumSources; ++s)
    {
        auto on = std::make_unique<Toggle> (*this, false), so = std::make_unique<Toggle> (*this, true);
        on->onClick = [this, s] { toggle (s); };
        so->onClick = [this, s] { solo (s); };
        on->setWantsKeyboardFocus (true); so->setWantsKeyboardFocus (true);
        addAndMakeVisible (*on); addAndMakeVisible (*so);
        onBtns.push_back (std::move (on)); soloBtns.push_back (std::move (so));
    }
    for (auto* b : { &allOnBtn, &closeBtn }) { addAndMakeVisible (*b); b->setWantsKeyboardFocus (true); }
    allOnBtn.onClick = [this]
    {
        proc.soloSource.store (-1);
        for (int s = 0; s < HitGenProcessor::kNumSources; ++s) if (s != HitGenProcessor::srcSampler && ! proc.sourceOn (s)) proc.setSourceOn (s, true);
        sync(); if (onChanged) onChanged();
    };
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    setLanguage ("en");
}

String ModesPanel::name (int s) const
{
    switch (s)
    {
        case HitGenProcessor::srcPattern: return T ("Desen (akor, bas, davul, melodi)", "Pattern (chords, bass, drums, melody)");
        case HitGenProcessor::srcLoop: return T ("Loop", "Loop");
        case HitGenProcessor::srcChoir: return T ("Koro", "Choir");
        case HitGenProcessor::srcSampler: return T ("Örnekleyici", "Sampler");
        case HitGenProcessor::srcPreview: return T ("Ön dinleme (Tarif, referans)", "Previews (Describe, reference)");
        default: return {};
    }
}

String ModesPanel::desc (int s) const
{
    switch (s)
    {
        case HitGenProcessor::srcPattern: return T ("Üretilen MIDI çalınırken duyulur.", "Heard while the generated MIDI plays.");
        case HitGenProcessor::srcLoop: return T ("Loop sekmesindeki döngü, taşıma ile birlikte çalar.", "The Loop tab's loop plays with the transport.");
        case HitGenProcessor::srcChoir: return T ("Koro sekmesindeki koro, akorları izleyerek çalar.", "The Choir tab's choir follows the chords.");
        case HitGenProcessor::srcSampler: return T ("Açıkken MIDI tuşları referansın seçili bölgesini çalar.", "When on, MIDI keys play the reference's selected region.");
        case HitGenProcessor::srcPreview: return T ("Dinle'ye basınca çalan tek seferlik sesler.", "One-off sounds you start with Listen.");
        default: return {};
    }
}

void ModesPanel::setLanguage (const String& l)
{
    lang = l;
    allOnBtn.setButtonText (T ("Soloyu kapat, tümünü aç", "Clear solo, turn all on"));
    allOnBtn.setTooltip (T ("Örnekleyici dışındaki tüm kaynakları açar ve soloyu kaldırır.", "Turns every source except the sampler on and clears solo."));
    closeBtn.setButtonText (T ("Kapat", "Close"));
    closeBtn.setTooltip (T ("Paneli kapatır (Esc).", "Closes the panel (Esc)."));
    setTitle (T ("Ses modları", "Sound modes"));
    setDescription (T ("Her ses kaynağını ayrı açıp kapatın. Solo yalnızca seçilen kaynağı duyurur, diğerlerinin modunu değiştirmez.",
                       "Turn each sound source on or off on its own. Solo plays only the chosen source and leaves the other modes as they are."));
    sync();
}

void ModesPanel::sync()
{
    const int so = proc.soloSource.load();
    for (int s = 0; s < (int) onBtns.size(); ++s)
    {
        auto& on = *onBtns[(size_t) s]; auto& sb = *soloBtns[(size_t) s];
        const bool v = proc.sourceOn (s);
        const String st = v ? T ("Açık", "On") : T ("Kapalı", "Off");
        if (on.getToggleState() != v || on.state != st)
        {
            on.setToggleState (v, dontSendNotification); on.state = st;
            on.setTitle (name (s) + ": " + st);
            on.setTooltip (name (s) + ": " + st + ". " + T ("Değiştirmek için tıklayın.", "Click to change."));
            on.repaint();
        }
        const bool sv = so == s; const String ss = T ("Solo", "Solo");
        if (sb.getToggleState() != sv || sb.state != ss)
        {
            sb.setToggleState (sv, dontSendNotification); sb.state = ss;
            sb.setTitle (name (s) + ": " + T ("solo ", "solo ") + (sv ? T ("açık", "on") : T ("kapalı", "off")));
            sb.setTooltip (T ("Yalnızca bu kaynağı duyurur. Tekrar basınca solo kalkar.", "Plays only this source. Press again to clear solo."));
            sb.repaint();
        }
        // solo başka kaynaktayken bu kaynak duyulmaz: satır soluk çizilir
    }
    repaint();
}

void ModesPanel::toggle (int s)
{
    if (s < 0 || s >= HitGenProcessor::kNumSources) return;
    const bool v = ! proc.sourceOn (s);
    proc.setSourceOn (s, v); sync();
    if (auto* h = getAccessibilityHandler()) h->postAnnouncement (name (s) + ": " + (v ? T ("açık", "on") : T ("kapalı", "off")), AccessibilityHandler::AnnouncementPriority::medium);
    if (onChanged) onChanged();
}

void ModesPanel::solo (int s)
{
    if (s < 0 || s >= HitGenProcessor::kNumSources) return;
    const bool clear = proc.soloSource.load() == s;
    proc.soloSource.store (clear ? -1 : s);
    if (! clear && ! proc.sourceOn (s)) proc.setSourceOn (s, true);   // kapalı kaynağı solo yapmak onu açar
    sync();
    if (auto* h = getAccessibilityHandler())
        h->postAnnouncement (clear ? T ("Solo kapandı; tüm açık kaynaklar duyuluyor.", "Solo cleared; all sources that are on can be heard.")
                                   : T ("Solo: ", "Solo: ") + name (s), AccessibilityHandler::AnnouncementPriority::medium);
    if (onChanged) onChanged();
}

String ModesPanel::summary() const
{
    const int so = proc.soloSource.load();
    if (so >= 0) return T ("Solo: ", "Solo: ") + name (so).upToFirstOccurrenceOf (" (", false, false);
    int c = 0; for (int s = 0; s < HitGenProcessor::kNumSources; ++s) if (proc.sourceOn (s)) ++c;
    return T ("Modlar ", "Modes ") + String (c) + "/" + String ((int) HitGenProcessor::kNumSources);
}

void ModesPanel::resized()
{
    closeBtn.setBounds (getWidth() - 100, 14, 84, 32);
    for (int s = 0; s < (int) onBtns.size(); ++s)
    {
        const int y = 64 + s * kRowH;
        onBtns[(size_t) s]->setBounds (getWidth() - 212, y + 8, 124, 42);
        soloBtns[(size_t) s]->setBounds (getWidth() - 82, y + 8, 66, 42);
    }
    allOnBtn.setBounds (16, getHeight() - 46, getWidth() - 32, 34);
}

void ModesPanel::paint (Graphics& g)
{
    const auto& P = lnf.pal(); auto r = getLocalBounds().toFloat().reduced (1);
    g.setColour (P.panel2); g.fillRoundedRectangle (r, 12); g.setColour (P.accent.withAlpha (.6f)); g.drawRoundedRectangle (r, 12, 1.4f);
    g.setColour (P.ink); g.setFont (lnf.font (17, true));
    g.drawText (T ("Ses modları", "Sound modes"), Rectangle<int> (18, 14, getWidth() - 140, 30), Justification::centredLeft);
    g.setColour (P.mute); g.setFont (lnf.font (12));
    g.drawText (T ("Her kaynak ayrı açılır; biri diğerini değiştirmez.", "Each source is separate; one never changes another."), Rectangle<int> (18, 40, getWidth() - 140, 18), Justification::centredLeft);
    const int so = proc.soloSource.load();
    for (int s = 0; s < (int) onBtns.size(); ++s)
    {
        const int y = 64 + s * kRowH;
        const bool heard = proc.sourceAudible (s), muted = so >= 0 && so != s;
        g.setColour (P.line); g.fillRect (16.0f, (float) y, getWidth() - 32.0f, 1.0f);
        g.setColour (P.ink.withAlpha (muted ? .5f : 1.0f)); g.setFont (lnf.font (14.5f, true));
        g.drawFittedText (name (s), Rectangle<int> (18, y + 7, getWidth() - 246, 22), Justification::centredLeft, 1, .8f);
        g.setColour (P.mute); g.setFont (lnf.font (12));
        const String extra = muted && proc.sourceOn (s) ? T ("  (solo nedeniyle duyulmuyor)", "  (silent because of solo)") : String();
        g.drawFittedText (desc (s) + extra, Rectangle<int> (18, y + 29, getWidth() - 246, 22), Justification::centredLeft, 1, .75f);
        ignoreUnused (heard);
    }
}

void ModesPanel::Toggle::paintButton (Graphics& g, bool over, bool down)
{
    const auto& P = o.lnf.pal(); auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    g.setColour (on ? P.accent.withAlpha (.2f) : P.panel); g.fillRoundedRectangle (r, 9);
    g.setColour (on ? P.accent : over ? P.ink.withAlpha (.6f) : P.line); g.drawRoundedRectangle (r, 9, on ? 2.0f : 1.2f);
    if (down) { g.setColour (P.ink.withAlpha (.08f)); g.fillRoundedRectangle (r, 9); }
    if (hasKeyboardFocus (false)) { g.setColour (P.focus); g.drawRoundedRectangle (r.expanded (.5f), 10, 2.0f); }
    auto t = r.reduced (solo ? 8.0f : 12.0f, 0);
    if (! solo)
    {   // durum noktası: açıkken dolu, kapalıyken boş halka
        auto d = t.removeFromLeft (14).withSizeKeepingCentre (12, 12);
        if (on) { g.setColour (P.accent); g.fillEllipse (d); } else { g.setColour (P.mute); g.drawEllipse (d.reduced (1), 1.6f); }
        t.removeFromLeft (8);
    }
    g.setColour (on ? P.ink : P.mute); g.setFont (o.lnf.font (14.5f, on));
    g.drawText (state, t, solo ? Justification::centred : Justification::centredLeft, true);
}

bool ModesPanel::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    const int c = k.getKeyCode();   // Shift+1 metin olarak '!' olur: tuş kodu kullanılır
    if (c >= '1' && c < '1' + HitGenProcessor::kNumSources)
    {
        if (k.getModifiers().isShiftDown()) solo ((int) (c - '1')); else toggle ((int) (c - '1'));
        return true;
    }
    return false;
}

void ModesPanel::visibilityChanged()
{
    if (isVisible()) { sync(); startTimerHz (8); if (! onBtns.empty()) onBtns[0]->grabKeyboardFocus(); }
    else stopTimer();
}
