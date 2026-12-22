#pragma once
// Right-click on a control asks the host (FL) for its own parameter menu: automation clip,
// link to controller, and so on. 
#include <juce_audio_processors/juce_audio_processors.h>

namespace fam
{
template <class Base>
class HostMenu : public Base
{
public:
    using Base::Base;
    const juce::AudioProcessorParameter* hostParam = nullptr;

    void mouseDown (const juce::MouseEvent& e) override
    {
        swallow = e.mods.isPopupMenu() && showHostMenu();
        if (! swallow) Base::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! swallow) Base::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! swallow) Base::mouseUp (e);
        swallow = false;
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Base::mouseDoubleClick (e); }

private:
    bool showHostMenu()
    {
        if (hostParam == nullptr) return false;
        auto* ed = dynamic_cast<juce::AudioProcessorEditor*> (this->getTopLevelComponent());
        if (ed == nullptr) ed = this->template findParentComponentOfClass<juce::AudioProcessorEditor>();
        if (ed == nullptr) return false;
        auto* ctx = ed->getHostContext();
        if (ctx == nullptr) return false;
        auto menu = ctx->getContextMenuForParameter (hostParam);
        if (menu == nullptr) return false;
        menu->showNativeMenu (ed->getMouseXYRelative());
        return true;
    }
    bool swallow = false;
};
} // namespace fam
