// Ses kaynağı modları: Desen, Loop, Koro, Örnekleyici, Ön dinleme. Her biri ayrı Açık/Kapalı; birini değiştirmek
// diğerlerini değiştirmez. Solo, kaynakların modlarına dokunmadan yalnızca seçilen kaynağı duyurur.
// Başlıktaki "Modlar" düğmesiyle açılır; Esc ya da düğme kapatır. Tümü klavyeyle kullanılabilir.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Ui.h"

class ModesPanel : public juce::Component, private juce::Timer
{
public:
    ModesPanel (HitGenProcessor& p, hgui::LookAndFeel& l);
    void setLanguage (const juce::String& lang);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override;
    std::function<void()> onClose;
    std::function<void()> onChanged;              // başlık düğmesinin sayısı güncellensin
    juce::String summary() const;                 // "Modlar 4/5" ya da "Solo: Koro"
    void toggle (int source);                     // testler ve kısayollar
    void solo (int source);                       // aynı kaynağa tekrar: solo kapanır
    static constexpr int kW = 520, kRowH = 58;
    static int height() { return 64 + HitGenProcessor::kNumSources * kRowH + 52; }

private:
    struct Toggle : juce::Button
    {
        ModesPanel& o; bool solo = false; juce::String state;
        Toggle (ModesPanel& p, bool isSolo) : juce::Button ({}), o (p), solo (isSolo) {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };
    HitGenProcessor& proc; hgui::LookAndFeel& lnf; juce::String lang = "en";
    std::vector<std::unique_ptr<Toggle>> onBtns, soloBtns;
    juce::TextButton allOnBtn, closeBtn;
    juce::String T (const char* tr, const char* en) const { return lang == "tr" ? juce::String::fromUTF8 (tr) : juce::String::fromUTF8 (en); }
    juce::String name (int s) const;
    juce::String desc (int s) const;
    void sync();
    void timerCallback() override { sync(); }
};
