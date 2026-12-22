#pragma once
// Your own villages: the box lists the built-in ones, then yours, then
// "Save this village..." and "Open the folder". A user preset is the plugin's full state (exactly what the DAW
// saves in a project), written to Documents/Hearsay/Villages/<name>.hearsay, so presets can be
// copied between computers and sent to friends.
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace fam
{
// A ComboBox that reports every pick, including the item already showing (a plain ComboBox stays silent then,
// so picking your preset again couldn't throw away your tweaks)
struct PresetBox : juce::ComboBox
{
    std::function<void (int)> onPick;
    void showPopup() override
    {
        if (! onPick) { juce::ComboBox::showPopup(); return; }
        juce::PopupMenu m (*getRootMenu());
        for (juce::PopupMenu::MenuItemIterator it (m, true); it.next();)
            it.getItem().isTicked = it.getItem().itemID != 0 && it.getItem().itemID == getSelectedId();
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withItemThatMustBeVisible (getSelectedId())
                             .withMinimumWidth (getWidth()).withMaximumNumColumns (1).withStandardItemHeight (getHeight()),
                         [safe = juce::Component::SafePointer<PresetBox> (this)] (int id)
                         {
                             if (safe == nullptr) return;
                             safe->hidePopup();   // tells the ComboBox its menu closed, or it never opens again
                             if (id != 0 && safe->onPick) safe->onPick (id);
                         });
    }
};

class PresetMenu
{
public:
    struct Look { juce::Colour bg, panel, text, muted, accent; };

    // currentUser lives in the processor, so the box still shows your preset's name after the window is reopened
    PresetMenu (juce::AudioProcessor& p, PresetBox& b, juce::Component& parent, juce::String pluginName, juce::String extension,
                juce::String& currentUserName, Look lk, std::function<void()> loaded = {})
        : proc (p), box (b), owner (parent), plugin (std::move (pluginName)), ext (std::move (extension)), currentUser (currentUserName),
          look (lk), afterLoad (std::move (loaded))
    {
        lastProgram = proc.getCurrentProgram();
        seenUser = currentUser;
        box.onPick = [this] (int id) { picked (id); };
        refresh();
    }

    juce::File folder() const
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (plugin).getChildFile ("Villages");
    }

    void refresh()
    {
        files = folder().findChildFiles (juce::File::findFiles, false, "*" + ext);
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileNameWithoutExtension().compareIgnoreCase (b.getFileNameWithoutExtension()) < 0; });
        box.clear (juce::dontSendNotification);
        box.addSectionHeading ("Factory");
        for (int i = 0; i < proc.getNumPrograms(); ++i) box.addItem (proc.getProgramName (i), i + 1);
        box.addSectionHeading ("Yours");
        if (files.isEmpty()) box.addItem ("(none yet: save one below)", kNone), box.setItemEnabled (kNone, false);
        for (int k = 0; k < files.size(); ++k) box.addItem (files[k].getFileNameWithoutExtension(), kUser + k);
        box.addSeparator();
        box.addItem ("Save this village...", kSave);
        box.addItem ("Open the folder", kFolder);
        show();
    }

    // call from the editor's timer: follows program changes and project loads made by the host
    void sync()
    {
        if (currentUser != seenUser) { seenUser = currentUser; lastProgram = proc.getCurrentProgram(); }   // a project brought its own name
        else if (proc.getCurrentProgram() != lastProgram) { lastProgram = proc.getCurrentProgram(); currentUser.clear(); seenUser.clear(); }
        if (box.getSelectedId() != shownId()) show();
    }

private:
    static constexpr int kUser = 1000, kSave = 900, kFolder = 901, kNone = 902;

    int shownId() const
    {
        if (currentUser.isNotEmpty())
            for (int k = 0; k < files.size(); ++k)
                if (files[k].getFileNameWithoutExtension() == currentUser) return kUser + k;
        return proc.getCurrentProgram() + 1;
    }
    void show()
    {
        box.setSelectedId (shownId(), juce::dontSendNotification);
    }

    void picked (int id)
    {
        if (id >= kUser && id - kUser < files.size())
        {
            juce::MemoryBlock mb;
            const auto f = files[id - kUser];
            if (f.loadFileAsData (mb) && isOurs (mb))
            {
                dropSessionOnly (mb);
                proc.setStateInformation (mb.getData(), (int) mb.getSize());
                lastProgram = proc.getCurrentProgram();
                currentUser = seenUser = f.getFileNameWithoutExtension();
                if (afterLoad) afterLoad();
            }
            else notify ("\"" + f.getFileNameWithoutExtension() + "\" isn't a " + plugin + " preset, or the file is damaged. Nothing changed.");
            show();
        }
        else if (id == kSave) { show(); askName(); }
        else if (id == kFolder) { show(); folder().createDirectory(); folder().startAsProcess(); }
        else if (id > 0 && id <= proc.getNumPrograms())
        {
            currentUser.clear(); seenUser.clear();
            proc.setCurrentProgram (id - 1);
            lastProgram = proc.getCurrentProgram();
            if (afterLoad) afterLoad();
        }
    }

    // settings that belong to the project, not to a sound (Play note, drag length): never stored in or taken from a preset
    static void dropSessionOnly (juce::MemoryBlock& mb)
    {
        if (auto x = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()))
        {
            for (auto* a : { "playNote", "captureBars" }) x->removeAttribute (a);
            mb.reset(); juce::AudioProcessor::copyXmlToBinary (*x, mb);
        }
    }

    // a preset file is the plugin's own saved state: its XML must have the same top tag as the state it writes now
    bool isOurs (const juce::MemoryBlock& mb) const
    {
        if (mb.getSize() == 0) return false;
        juce::MemoryBlock now;
        proc.getStateInformation (now);
        const auto a = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        const auto b = juce::AudioProcessor::getXmlFromBinary (now.getData(), (int) now.getSize());
        return a != nullptr && b != nullptr && a->getTagName() == b->getTagName();
    }

    bool save (const juce::String& name)
    {
        const auto legal = juce::File::createLegalFileName (name.trim());
        if (legal.isEmpty()) return false;
        const auto before = currentUser;
        currentUser = legal;   // first, so the file carries its own name
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        dropSessionOnly (mb);
        if (! folder().createDirectory() || ! folder().getChildFile (legal + ext).replaceWithData (mb.getData(), mb.getSize()))
        {
            currentUser = before;
            return false;
        }
        seenUser = legal;
        refresh();
        return true;
    }

    // a small panel inside the plugin window (a separate pop-up window can end up behind the DAW)
    struct Prompt : juce::Component
    {
        Prompt (PresetMenu& m, const juce::String& start) : menu (m)
        {
            for (auto* c : { (juce::Component*) &name, (juce::Component*) &ok, (juce::Component*) &cancel }) addAndMakeVisible (c);
            name.setText (start, false);
            name.setSelectAllWhenFocused (true);
            name.setColour (juce::TextEditor::backgroundColourId, m.look.bg);
            name.setColour (juce::TextEditor::textColourId, m.look.text);
            name.setColour (juce::TextEditor::outlineColourId, m.look.muted);
            name.setColour (juce::TextEditor::focusedOutlineColourId, m.look.accent);
            name.setFont (juce::FontOptions (16.f));
            name.onReturnKey = [this] { commit(); };
            name.onEscapeKey = [this] { close(); };
            ok.onClick = [this] { commit(); };
            cancel.onClick = [this] { close(); };
            ok.setColour (juce::TextButton::buttonColourId, m.look.accent);
            ok.setColour (juce::TextButton::textColourOffId, m.look.bg);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black.withAlpha (0.55f));
            auto r = card();
            g.setColour (menu.look.panel); g.fillRoundedRectangle (r.toFloat(), 8.f);
            g.setColour (menu.look.accent); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.f, 1.2f);
            g.setColour (menu.look.text); g.setFont (juce::FontOptions (17.f, juce::Font::bold));
            g.drawText ("Save this village", r.getX() + 18, r.getY() + 14, r.getWidth() - 36, 22, juce::Justification::left);
            g.setColour (menu.look.muted); g.setFont (juce::FontOptions (13.f));
            g.drawText (error.isNotEmpty() ? error : "Same name as an existing preset replaces it.", r.getX() + 18, r.getY() + 84, r.getWidth() - 36, 18,
                        juce::Justification::left);
        }
        juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (380, 150); }
        void resized() override
        {
            auto r = card().reduced (18);
            name.setBounds (r.getX(), r.getY() + 30, r.getWidth(), 28);
            cancel.setBounds (r.getRight() - 200, r.getBottom() - 26, 92, 26);
            ok.setBounds (r.getRight() - 96, r.getBottom() - 26, 96, 26);
        }
        void mouseDown (const juce::MouseEvent& e) override { if (! card().contains (e.getPosition())) close(); }
        void commit()
        {
            if (menu.save (name.getText())) close();
            else { error = "Couldn't save that name: try another."; repaint(); }
        }
        void close() { setVisible (false); }   // freed by the next askName() or with the editor

        PresetMenu& menu;
        juce::TextEditor name;
        juce::TextButton ok { "Save" }, cancel { "Cancel" };
        juce::String error;
    };

    // a message in the plugin window; any click closes it
    struct Notice : juce::Component
    {
        Notice (PresetMenu& m, juce::String t) : menu (m), text (std::move (t)) {}
        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black.withAlpha (0.55f));
            auto r = getLocalBounds().withSizeKeepingCentre (380, 96);
            g.setColour (menu.look.panel); g.fillRoundedRectangle (r.toFloat(), 8.f);
            g.setColour (menu.look.accent); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.f, 1.2f);
            g.setColour (menu.look.text); g.setFont (juce::FontOptions (14.f));
            g.drawFittedText (text, r.reduced (18, 12).withTrimmedBottom (18), juce::Justification::centredLeft, 3);
            g.setColour (menu.look.muted); g.setFont (juce::FontOptions (12.f));
            g.drawText ("Click to close", r.reduced (18, 10), juce::Justification::bottomRight);
        }
        void mouseDown (const juce::MouseEvent&) override { setVisible (false); }
        PresetMenu& menu;
        juce::String text;
    };

    void notify (const juce::String& text)
    {
        notice = std::make_unique<Notice> (*this, text);
        owner.addAndMakeVisible (*notice);
        notice->setBounds (owner.getLocalBounds());
    }

    void askName()
    {
        prompt = std::make_unique<Prompt> (*this, currentUser.isNotEmpty() ? currentUser : proc.getProgramName (proc.getCurrentProgram()) + " (mine)");
        owner.addAndMakeVisible (*prompt);
        prompt->setBounds (owner.getLocalBounds());
        prompt->name.grabKeyboardFocus();
    }

    juce::AudioProcessor& proc;
    PresetBox& box;
    juce::Component& owner;
    juce::String plugin, ext;
    juce::String& currentUser;   // the processor's: saved with the project
    juce::String seenUser;       // what sync() last saw there, to tell a project load from a program change
    Look look;
    std::function<void()> afterLoad;
    juce::Array<juce::File> files;
    int lastProgram = -1;
    std::unique_ptr<Prompt> prompt;
    std::unique_ptr<Notice> notice;
};
} // namespace fam
