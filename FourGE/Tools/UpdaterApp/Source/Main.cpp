// =====================================================================
//  up4date (was "4GE UPDATER"; renamed by the owner 2026-12-04; also keeps 4TUNE, MAKINA and the optional 4GE BETA up to date) (owner 2026-11-24: "a program in the background with the 4GE look and the sonicsystems logo",
//  "the box every 10 minutes annoys me"). A tray app:
//   - every 10 minutes asks GitHub for the release "4ge-latest" (the CI build of every push to main);
//   - a new build + AUTO on + FL Studio closed -> downloads the zip, unpacks it, swaps
//     C:\Program Files\Common Files\VST3\4GE.vst3 (the new copy goes next to the old one first: a failed copy never leaves
//     FL without 4GE); FL open -> waits and swaps after FL closes;
//   - NEVER a pop-up: the state is in the tray icon's tooltip and in the window (click the tray icon);
//   - %LOCALAPPDATA%\up4date: settings.xml (installed build, AUTO) + log.txt.
//  SELF-UPDATE (owner 2026-12-03: "aktualizator ktory bedzie updateowal aktualizator"): CI stamps the exe with its commit
//  (UPDATER_BUILD) and puts 4GE-Updater-version.txt (the same commit) into the release next to 4GE-Updater-Windows.zip.
//  Another id on GitHub -> download the zip, take "up4date.exe", a hidden helper script waits until this exe quits,
//  copies the new one over it and starts it again. A "dev" build (local) never replaces itself.
//  Started at logon by a scheduled task with the highest rights (Zainstaluj_up4date.bat), --background = tray only.
// =====================================================================
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <string_view>
#include "BinaryData.h"
#include "DoomsdayBrand.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <tlhelp32.h>
#endif

namespace upd
{
    using namespace juce;
    static const char* repo = "ssonicsystemss/Doomsday";
    // the plugins it keeps up to date (owner 2026-12-04: "zeby update robil tez do 4tune"); key = prefix of the saved settings
    struct Product { const char* name; const char* tag; const char* asset; const char* vst3; const char* key; bool optIn = false; };
    static constexpr Product products[] {
        { "4GE",   "4ge-latest",   "4GE-VST3-Windows.zip",   "4GE.vst3",   "" },          // (4GE keeps the old keys: installed / installedDate / installedMsg)
        { "4TUNE", "4tune-latest", "4TUNE-VST3-Windows.zip", "4TUNE.vst3", "tune_" },
        { "4GE BETA", "4ge-beta", "4GE-BETA-VST3-Windows.zip", "4GE BETA.vst3", "beta_", true },
        { "MAKINA", "makina-latest", "MAKINA-VST3-Windows.zip", "MAKINA.vst3", "makina_" } };        // (owner 2026-12-27; new products go at the end)
    static constexpr int numProducts = (int) std::size (products);
    static constexpr int betaIndex = 2;
    static constexpr bool updateEnabled (const Product& p, bool betaRequested) { return ! p.optIn || betaRequested; }
    static_assert (updateEnabled (products[0], false) && updateEnabled (products[1], false) && updateEnabled (products[3], false));
    static_assert (! updateEnabled (products[betaIndex], false) && updateEnabled (products[betaIndex], true));
    static_assert (std::string_view (products[betaIndex].vst3) != products[0].vst3);
    static_assert (std::string_view (products[betaIndex].tag) != products[0].tag);
    static_assert (std::string_view (products[betaIndex].key) != products[0].key);
    static const char* selfZipName = "up4date-Windows.zip";
    static const char* selfVersionName = "up4date-version.txt";
   #ifndef UPDATER_BUILD
    #define UPDATER_BUILD "dev"
   #endif
    static String ownBuild() { return String (UPDATER_BUILD).trim(); }
    static String shortId (const String& s) { return s.length() == 40 ? s.substring (0, 7) : s; }

    // ---- 4GE palette (FourGE/Source/GUI/Palette.h)
    namespace col
    {
        static const Colour ground (0xff111214), panel (0xff17181b), control (0xff1d1f23), line (0xff26292e),
                            red (0xffe33135), hot (0xfff05a50), silver (0xffd5d7da), dim (0xffa2a7ae), green (0xff4caf6a), amber (0xffe6a23c);
    }
    static Font barlow (float h, bool bold)
    {
        static auto med = Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedMedium_ttf, BinaryData::BarlowSemiCondensedMedium_ttfSize);
        static auto bld = Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedBold_ttf, BinaryData::BarlowSemiCondensedBold_ttfSize);
        return Font (FontOptions (bold ? bld : med).withHeight (h));
    }

    // %LOCALAPPDATA%\up4date (owner 2026-12-04: the updater is called "up4date"; the old 4GE_Updater settings move over once)
    static File dataDir()
    {
        auto base = File::getSpecialLocation (File::userApplicationDataDirectory).getParentDirectory().getChildFile ("Local");
       #if ! JUCE_WINDOWS
        base = File::getSpecialLocation (File::userApplicationDataDirectory);
       #endif
        auto d = base.getChildFile ("up4date");
        if (! d.isDirectory())
        {
            d.createDirectory();
            const auto old = base.getChildFile ("4GE_Updater").getChildFile ("settings.xml");
            if (old.existsAsFile()) old.copyFileTo (d.getChildFile ("settings.xml"));
        }
        return d;
    }
    static File vst3Target (const Product& p)
    {
       #if JUCE_WINDOWS
        return File ("C:\\Program Files\\Common Files\\VST3").getChildFile (p.vst3);
       #else
        return dataDir().getChildFile ("VST3").getChildFile (p.vst3);           // (Linux build = a compile check)
       #endif
    }
    static void log (const String& m)
    {
        auto f = dataDir().getChildFile ("log.txt");
        if (f.getSize() > 512 * 1024) f.deleteFile();
        f.appendText (Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S  ") + m + "\n");
    }
    static bool flOpen()
    {
       #if JUCE_WINDOWS
        bool found = false;
        HANDLE snap = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return false;
        PROCESSENTRY32W e; e.dwSize = sizeof (e);
        if (Process32FirstW (snap, &e))
            do { const String n (e.szExeFile); if (n.equalsIgnoreCase ("FL64.exe") || n.equalsIgnoreCase ("FL.exe")) { found = true; break; } }
            while (Process32NextW (snap, &e));
        CloseHandle (snap);
        return found;
       #else
        return false;
       #endif
    }

    struct Release { bool ok = false; String id, sha, url, date, msg, error, selfZip, selfVersionUrl; };

    static std::unique_ptr<InputStream> open (const String& address, int timeoutMs = 30000)
    {
        auto o = URL::InputStreamOptions (URL::ParameterHandling::inAddress)
                    .withExtraHeaders ("User-Agent: up4date\r\nAccept: application/vnd.github+json\r\n")
                    .withConnectionTimeoutMs (timeoutMs).withNumRedirectsToFollow (10);
        return URL (address).createInputStream (o);
    }
    static Release fetchLatest (const Product& p)
    {
        Release r;
        auto in = open (String ("https://api.github.com/repos/") + repo + "/releases/tags/" + p.tag);
        if (in == nullptr) { r.error = "no connection to GitHub"; return r; }
        const var j = JSON::parse (in->readEntireStreamAsString());
        if (auto* assets = j["assets"].getArray())
            for (auto& a : *assets)
            {
                const String n = a["name"].toString();
                if (n == p.asset)
                {
                    r.url = a["browser_download_url"].toString(); r.date = a["updated_at"].toString();
                    // A replaced beta asset has a new GitHub asset ID even while the release notes are being edited.
                    if (p.optIn && a["id"].toString().isNotEmpty()) r.id = "asset:" + a["id"].toString();
                }
                else if (n == selfZipName) r.selfZip = a["browser_download_url"].toString();
                else if (n == selfVersionName) r.selfVersionUrl = a["browser_download_url"].toString();
            }
        if (r.url.isEmpty()) { r.error = String ("no ") + p.name + " package in the release"; return r; }
        const String body = j["body"].toString();
        const int c = body.indexOf ("commit ");
        if (c >= 0) { const String s = body.substring (c + 7, c + 47); if (s.containsOnly ("0123456789abcdef") && s.length() == 40) r.sha = s; }
        if (r.id.isEmpty()) r.id = r.sha.isNotEmpty() ? r.sha : r.date;
        if (r.sha.isNotEmpty())
        {
            // one question per commit: GitHub allows 60 anonymous API calls an hour (4 products x 6 checks). Only the update thread comes here.
            static std::map<String, String> known;
            if (const auto it = known.find (r.sha); it != known.end()) r.msg = it->second;
            else if (auto cin = open (String ("https://api.github.com/repos/") + repo + "/commits/" + r.sha))
            {
                r.msg = JSON::parse (cin->readEntireStreamAsString())["commit"]["message"].toString().upToFirstOccurrenceOf ("\n", false, false);
                if (r.msg.isNotEmpty()) known[r.sha] = r.msg;
            }
        }
        const Time t = Time::fromISO8601 (r.date);
        if (t.toMilliseconds() > 0) r.date = t.formatted ("%Y-%m-%d %H:%M");
        r.ok = true;
        return r;
    }

    // download + unpack + swap (background thread). Returns "" or the error.
    static String install (const Product& p, const Release& r, std::function<void (const String&)> status,
                           std::function<bool()> allowed)
    {
        if (! allowed()) return "DISABLED";
        auto tmp = File::getSpecialLocation (File::tempDirectory).getChildFile (String (p.name) + "_update");
        tmp.deleteRecursively(); tmp.createDirectory();
        auto zip = tmp.getChildFile ("plugin.zip");
        status ("downloading...");
        {
            auto in = open (r.url, 60000);
            if (in == nullptr) return "the download did not start";
            FileOutputStream out (zip);
            if (! out.openedOk()) return "cannot write " + zip.getFullPathName();
            if (out.writeFromInputStream (*in, -1) < 1000) return "the download is empty";
        }
        status ("unpacking...");
        { ZipFile z (zip); const auto res = z.uncompressTo (tmp, true); if (res.failed()) return "unzip: " + res.getErrorMessage(); }
        Array<File> found = tmp.findChildFiles (File::findDirectories, true, p.vst3);
        if (found.isEmpty() || (p.optIn && found.size() != 1)) return String ("missing or invalid ") + p.vst3 + " in the package";
        if (p.optIn && ! tmp.findChildFiles (File::findDirectories, true, products[0].vst3).isEmpty())
            return "the beta package also contains stable 4GE";
       #if JUCE_WINDOWS
        if (p.optIn && ! found[0].getChildFile ("Contents/x86_64-win").getChildFile (p.vst3).existsAsFile())
            return "the Windows VST3 binary is missing";
       #endif
        if (! allowed()) { tmp.deleteRecursively(); return "DISABLED"; }
        if (flOpen()) return "FL";
        status ("installing...");
        const File dst = vst3Target (p), neu = dst.getSiblingFile (String (p.vst3) + ".new"), old = dst.getSiblingFile (String (p.vst3) + ".old");
        dst.getParentDirectory().createDirectory();
        neu.deleteRecursively(); old.deleteRecursively();
        if (! found[0].copyDirectoryTo (neu)) return "cannot write into " + dst.getParentDirectory().getFullPathName() + " (administrator rights?)";
        if (! allowed()) { neu.deleteRecursively(); tmp.deleteRecursively(); return "DISABLED"; }
        if (flOpen()) { neu.deleteRecursively(); return "FL"; }
        if (dst.exists() && ! dst.moveFileTo (old)) { neu.deleteRecursively(); return String ("the old ") + p.vst3 + " is in use (FL / a scan?)"; }
        if (! neu.moveFileTo (dst)) { old.moveFileTo (dst); return String ("cannot put the new ") + p.vst3 + " in place"; }
        old.deleteRecursively();
        tmp.deleteRecursively();
        return {};
    }

    // ---------------------------------------------------------------- SELF-UPDATE
    // the updater's build on GitHub ("" = unknown / not published yet)
    static String fetchSelfVersion (const Release& r)
    {
        if (r.selfVersionUrl.isEmpty() || r.selfZip.isEmpty()) return {};
        auto in = open (r.selfVersionUrl);
        if (in == nullptr) return {};
        const String s = in->readEntireStreamAsString().trim();
        return s.length() >= 7 && s.length() <= 64 && s.containsOnly ("0123456789abcdefABCDEF") ? s : String();
    }
    static bool selfUpdateWanted (const String& remote) { return remote.isNotEmpty() && ownBuild() != "dev" && ! remote.equalsIgnoreCase (ownBuild()); }

    // download the updater zip, take the new exe and hand it to a hidden helper that swaps it after this process quits.
    // Returns "" (the caller quits now) or the error.
    static String prepareSelfUpdate (const Release& r, bool showWindow)
    {
        auto tmp = File::getSpecialLocation (File::tempDirectory).getChildFile ("up4date_self");
        tmp.deleteRecursively(); tmp.createDirectory();
        auto zip = tmp.getChildFile ("updater.zip");
        {
            auto in = open (r.selfZip, 60000);
            if (in == nullptr) return "the download did not start";
            FileOutputStream out (zip);
            if (! out.openedOk()) return "cannot write " + zip.getFullPathName();
            if (out.writeFromInputStream (*in, -1) < 1000) return "the download is empty";
        }
        { ZipFile z (zip); const auto res = z.uncompressTo (tmp, true); if (res.failed()) return "unzip: " + res.getErrorMessage(); }
        Array<File> found = tmp.findChildFiles (File::findFiles, true, "up4date.exe");
        if (found.isEmpty()) return "no up4date.exe in the package";
        {
            FileInputStream fin (found[0]); char mz[2] {};
            if (found[0].getSize() < 100 * 1024 || fin.read (mz, 2) != 2 || mz[0] != 'M' || mz[1] != 'Z') return "the new exe looks broken";
        }
        const File exe = File::getSpecialLocation (File::currentExecutableFile);
        const File neu = exe.getSiblingFile ("up4date.new.exe");
        neu.deleteFile();
        if (! found[0].copyFileTo (neu)) return "cannot write next to " + exe.getFullPathName();
       #if JUCE_WINDOWS
        // the helper: wait until this exe is free (up to ~40 s), copy the new one over it, start it again, clean up
        const File bat = exe.getSiblingFile ("self_update.bat");
        String s;
        s << "@echo off\r\n"
          << "set n=0\r\n"
          << ":retry\r\n"
          << "ping -n 2 127.0.0.1 >nul\r\n"
          << "set /a n+=1\r\n"
          << "copy /Y \"" << neu.getFullPathName() << "\" \"" << exe.getFullPathName() << "\" >nul 2>&1\r\n"
          << "if errorlevel 1 if %n% lss 40 goto retry\r\n"
          << "del /Q \"" << neu.getFullPathName() << "\" >nul 2>&1\r\n"
          << "start \"\" \"" << exe.getFullPathName() << "\"" << (showWindow ? "" : " --background") << "\r\n"
          << "del /Q \"%~f0\" >nul 2>&1\r\n";
        if (! bat.replaceWithText (s, false, false, "\r\n")) return "cannot write the helper script";
        std::wstring cmd = std::wstring (L"cmd.exe /c \"") + bat.getFullPathName().toWideCharPointer() + L"\"";
        STARTUPINFOW si {}; si.cb = sizeof (si); PROCESS_INFORMATION pi {};
        if (! CreateProcessW (nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr,
                              exe.getParentDirectory().getFullPathName().toWideCharPointer(), &si, &pi))
            return "cannot start the helper script";
        CloseHandle (pi.hThread); CloseHandle (pi.hProcess);
       #else
        (void) showWindow;
       #endif
        tmp.deleteRecursively();
        return {};
    }

    // ---------------------------------------------------------------- the window
    struct Look : LookAndFeel_V4
    {
        Font getTextButtonFont (TextButton&, int h) override { return barlow (jmin (17.f, (float) h * 0.55f), true); }
    };
    class Panel : public Component, private Timer
    {
    public:
        std::function<void()> onCheck, onUpdate, onAuto, onBeta;
        ~Panel() override { setLookAndFeel (nullptr); }
        Panel()
        {
            setLookAndFeel (&look);
            for (auto* b : { &checkBtn, &updateBtn, &autoBtn, &betaBtn })
            {
                addAndMakeVisible (*b);
                b->setColour (TextButton::buttonColourId, col::control); b->setColour (TextButton::buttonOnColourId, col::red);
                b->setColour (TextButton::textColourOffId, col::silver); b->setColour (TextButton::textColourOnId, Colours::white);
            }
            autoBtn.setClickingTogglesState (true);
            betaBtn.setClickingTogglesState (true);
            for (int k = 0; k < numProducts; ++k) { state[k] = "starting..."; stateColour[k] = col::dim; }
            setBeta (false);
            checkBtn.onClick = [this] { if (onCheck) onCheck(); };
            updateBtn.onClick = [this] { if (onUpdate) onUpdate(); };
            autoBtn.onClick = [this] { if (onAuto) onAuto(); };
            betaBtn.onClick = [this] { if (onBeta) onBeta(); };
            setSize (620, cardTop + numProducts * (cardH + cardGap) + infoH + 12 + 30 + 32);
            startTimerHz (2);
        }
        String installed[numProducts], latest[numProducts], latestMsg[numProducts];
        static constexpr int cardTop = 66, cardH = 96, cardGap = 8, infoH = 84;
        String state[numProducts];          // each plugin's own status (its panel)
        Colour stateColour[numProducts];
        String status, lastCheck = "-", updater = "build " + shortId (ownBuild());
        Colour statusColour = col::dim;
        void setAuto (bool on) { autoBtn.setToggleState (on, dontSendNotification); autoBtn.setButtonText (on ? "AUTO: ON" : "AUTO: OFF"); }
        void setBeta (bool on) { betaBtn.setToggleState (on, dontSendNotification); betaBtn.setButtonText (on ? "BETA: ON" : "BETA: OFF"); }
        void paint (Graphics& g) override
        {
            g.fillAll (col::ground);
            doomsday::brand::drawBadge (g, { 18.f, 14.f, 70.f, 36.f }, 0.55f, RectanglePlacement::xLeft | RectanglePlacement::yMid);
            {
                // the name: up 4 date (the 4 in red, like 4GE / 4TUNE)
                const auto f = barlow (28.f, true); g.setFont (f); float x = 104.f;
                for (auto [t, c] : { std::pair<const char*, Colour> { "up", col::silver }, { "4", col::red }, { "date", col::silver } })
                { g.setColour (c); g.drawText (t, (int) x, 10, 80, 32, Justification::left); x += GlyphArrangement::getStringWidth (f, t); }
            }
            g.setColour (col::dim); g.setFont (barlow (13.f, false));
            g.drawText ("4GE, 4TUNE and MAKINA updates, with optional side-by-side 4GE BETA", 104, 38, 500, 16, Justification::left);
            auto card = [&] (float top, float h)
            {
                const auto r = juce::Rectangle<float> (18.f, top, (float) getWidth() - 36.f, h);
                g.setColour (col::panel); g.fillRoundedRectangle (r, 5.f);
                g.setColour (col::line); g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
            };
            int y = 0;
            auto row = [&] (const String& k, const String& v, Colour c, float h = 15.f)
            {
                g.setColour (col::dim); g.setFont (barlow (12.f, true)); g.drawText (k, 32, y, 120, 20, Justification::left);
                g.setColour (c); g.setFont (barlow (h, false)); g.drawFittedText (v, 150, y, getWidth() - 182, 20, Justification::left, 1, 0.8f);
                y += 24;
            };
            // one panel per plugin: its name (a leading 4 in red), its own status, installed / on GitHub
            for (int k = 0; k < numProducts; ++k)
            {
                const float top = (float) (cardTop + k * (cardH + cardGap));
                card (top, (float) cardH);
                const String n (products[k].name);
                const auto f = barlow (22.f, true); g.setFont (f);
                const String four = n.startsWithChar ('4') ? "4" : "";
                g.setColour (col::red); g.drawText (four, 32, (int) top + 8, 20, 26, Justification::left);
                const float w4 = GlyphArrangement::getStringWidth (f, four);
                g.setColour (col::silver); g.drawText (n.substring (four.length()), 32 + (int) w4, (int) top + 8, 100, 26, Justification::left);
                g.setColour (stateColour[k]); g.setFont (barlow (16.f, false)); g.drawFittedText (state[k], 150, (int) top + 10, getWidth() - 182 - (products[k].optIn ? 116 : 0), 22, Justification::left, 1, 0.8f);
                y = (int) top + 40;
                row ("INSTALLED", installed[k].isEmpty() ? String ("-") : installed[k], col::silver);
                row ("ON GITHUB", latest[k].isEmpty() ? String ("-") : latest[k] + (latestMsg[k].isNotEmpty() ? "  -  " + latestMsg[k] : String()), col::dim, 13.f);
            }
            // the shared part
            const int infoTop = cardTop + numProducts * (cardH + cardGap);
            card ((float) infoTop, (float) infoH);
            y = infoTop + 10;
            row ("LAST CHECK", lastCheck, col::dim, 13.f);
            row ("UPDATER", updater, col::dim, 13.f);
            row ("FL STUDIO", flOpen() ? "open (new builds are swapped after FL closes)" : "closed", col::dim, 13.f);
            g.setColour (col::dim.withAlpha (0.7f)); g.setFont (barlow (11.f, false));
            g.drawText ("closing the window keeps it running in the tray (right-click the tray icon: QUIT)", 18, getHeight() - 20, getWidth() - 36, 14, Justification::left);
        }
        void resized() override
        {
            const int y = cardTop + numProducts * (cardH + cardGap) + infoH + 12, h = 30;
            betaBtn.setBounds (getWidth() - 18 - 12 - 100, cardTop + betaIndex * (cardH + cardGap) + 7, 100, 26);
            checkBtn.setBounds (18, y, 150, h); updateBtn.setBounds (176, y, 170, h); autoBtn.setBounds (getWidth() - 18 - 130, y, 130, h);
        }
    private:
        void timerCallback() override { repaint(); }
        Look look;
        TextButton checkBtn { "CHECK NOW" }, updateBtn { "UPDATE NOW" }, autoBtn { "AUTO: ON" }, betaBtn { "BETA: OFF" };
    };

    class Window : public DocumentWindow
    {
    public:
        explicit Window (Panel* p) : DocumentWindow ("up4date", col::ground, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
        {
            setUsingNativeTitleBar (true);
            setContentNonOwned (p, true);
            centreWithSize (getWidth(), getHeight());
            setResizable (false, false);
        }
        void closeButtonPressed() override { setVisible (false); }     // back to the tray
    };

    // ---------------------------------------------------------------- the tray + the logic
    class App;
    class Tray : public SystemTrayIconComponent
    {
    public:
        std::function<void()> onOpen, onCheck, onQuit;
        Tray()
        {
            // the hidden-icons / tray icon = the app icon "u4d" (white letters, a red 4 - owner 2026-12-04)
            const auto img = ImageCache::getFromMemory (BinaryData::up4date_icon_png, BinaryData::up4date_icon_pngSize).rescaled (32, 32, Graphics::highResamplingQuality);
            setIconImage (img, img);
            setIconTooltip ("up4date");
        }
        void mouseDown (const MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
            {
                PopupMenu m;
                m.addItem ("Open up4date", [this] { if (onOpen) onOpen(); });
                m.addItem ("Check now", [this] { if (onCheck) onCheck(); });
                m.addSeparator();
                m.addItem ("Quit (no more updates until the next logon)", [this] { if (onQuit) onQuit(); });
                m.showMenuAsync (PopupMenu::Options());
            }
            else if (onOpen) onOpen();
        }
    };

    class Controller : private Timer, private Thread
    {
    public:
        Controller (bool background) : Thread ("up4date")
        {
            PropertiesFile::Options o; o.applicationName = "settings"; o.filenameSuffix = ".xml"; o.folderName = "up4date";
            settings = std::make_unique<PropertiesFile> (dataDir().getChildFile ("settings.xml"), o);
            panel.onCheck = [this] { request (false); };
            panel.onUpdate = [this] { request (true); };
            panel.onAuto = [this] { settings->setValue ("auto", ! autoOn()); settings->saveIfNeeded(); panel.setAuto (autoOn()); };
            panel.setAuto (autoOn());
            betaEnabled = settings->getBoolValue ("beta_enabled", false);
            panel.setBeta (betaEnabled.load());
            panel.onBeta = [this]
            {
                const bool enabled = ! betaEnabled.load();
                betaEnabled = enabled;
                settings->setValue ("beta_enabled", enabled); settings->saveIfNeeded();
                panel.setBeta (enabled);
                if (! enabled) pending[betaIndex] = false;
                request (false);
            };
            if (! betaEnabled) panel.state[betaIndex] = "off - enable to install";
            for (int k = 0; k < numProducts; ++k) panel.installed[k] = installedText (products[k]);
            window = std::make_unique<Window> (&panel);
            tray.onOpen = [this] { show(); };
            tray.onCheck = [this] { request (false); };
            tray.onQuit = [] { JUCEApplication::getInstance()->systemRequestedQuit(); };
            if (! background) show();
            log ("start" + String (background ? " (background)" : ""));
            startTimer (1000);                                   // a second tick: the 10-minute check + "FL closed now -> swap"
        }
        ~Controller() override { stopTimer(); signalThreadShouldExit(); notify(); stopThread (60000); }
        void show() { window->setVisible (true); window->toFront (true); }
    private:
        bool autoOn() const { return settings->getBoolValue ("auto", true); }
        bool enabled (const Product& p) const { return updateEnabled (p, betaEnabled.load()); }
        static String key (const Product& p, const char* k) { return String (p.key) + k; }
        String installedText (const Product& p) const
        {
            if (! vst3Target (p).exists()) return "not installed";
            const String d = settings->getValue (key (p, "installedDate")), m = settings->getValue (key (p, "installedMsg"));
            return settings->getValue (key (p, "installed")).isEmpty() ? String ("unknown (not installed by the updater yet)") : d + (m.isNotEmpty() ? "  -  " + m : String());
        }
        void request (bool forceInstall) { wantInstall = forceInstall || wantInstall.load(); wantCheck = true; if (! isThreadRunning()) startThread(); else notify(); }
        void timerCallback() override
        {
            const auto now = Time::getMillisecondCounter();
            if (lastAuto == 0 || now - lastAuto > 10u * 60u * 1000u) { lastAuto = now; request (false); }
            bool waiting = false; for (auto& w : pending) waiting |= w.load();
            if (waiting && autoOn() && ! flOpen() && ! busy) request (false);                    // waited for FL: swap now
        }
        void setStatus (const String& s, Colour c)
        {
            MessageManager::callAsync ([this, s, c] { panel.status = s; panel.statusColour = c; tray.setIconTooltip ("up4date - " + s); panel.repaint(); });
        }
        // the STATUS line = one short state per plugin ("4GE: up to date   |   4TUNE: updated (...)"), the worst colour wins
        String state[numProducts]; int sev[numProducts] {};
        void setState (int k, const String& s, int severity)                 // severity 0 ok, 1 busy, 2 waiting / warning, 3 error
        {
            state[k] = s; sev[k] = severity;
            String all; int worst = 0;
            for (int i = 0; i < numProducts; ++i) if (state[i].isNotEmpty()) { all << (all.isEmpty() ? "" : "   |   ") << products[i].name << ": " << state[i]; worst = jmax (worst, sev[i]); }
            const Colour c[4] { col::green, col::dim, col::amber, col::red };
            MessageManager::callAsync ([this, k, s, cc = c[severity]] { panel.state[k] = s; panel.stateColour[k] = cc; panel.repaint(); });
            setStatus (all, c[worst]);
        }
        void run() override
        {
            while (! threadShouldExit())
            {
                if (wantCheck.exchange (false))
                {
                    busy = true;
                    const bool force = wantInstall.exchange (false);
                    Release self;
                    for (int k = 0; k < numProducts && ! threadShouldExit(); ++k)
                    {
                        const Product& p = products[k];
                        if (! enabled (p))
                        {
                            pending[k] = false;
                            setState (k, vst3Target (p).exists() ? "paused - installed beta kept" : "off - enable to install", 1);
                            continue;
                        }
                        setState (k, "checking GitHub...", 1);
                        const Release r = fetchLatest (p);
                        if (k == 0) self = r;                                                // (the updater's own files sit in the 4GE release)
                        MessageManager::callAsync ([this, r, k] { panel.lastCheck = Time::getCurrentTime().formatted ("%H:%M:%S");
                                                                  if (r.ok) { panel.latest[k] = r.date; panel.latestMsg[k] = r.msg; } panel.repaint(); });
                        if (! r.ok) { pending[k] = false; setState (k, "cannot check: " + r.error, 2); log (String (p.name) + " check: " + r.error); continue; }
                        if (r.id == settings->getValue (key (p, "installed")) && vst3Target (p).exists()) { setState (k, "up to date", 0); pending[k] = false; continue; }
                        if (! enabled (p)) { pending[k] = false; setState (k, "beta updates paused", 1); continue; }
                        if (! autoOn() && ! force) { pending[k] = false; setState (k, "new build ready - press UPDATE NOW", 2); continue; }
                        if (flOpen()) { setState (k, "new build waits for FL Studio to close", 2); pending[k] = true; continue; }
                        const String err = install (p, r, [this, k] (const String& st) { setState (k, st, 1); }, [this, k] { return enabled (products[k]); });
                        if (err.isEmpty())
                        {
                            MessageManager::callAsync ([this, r, k]
                            {
                                const Product& pp = products[k];
                                settings->setValue (key (pp, "installed"), r.id); settings->setValue (key (pp, "installedDate"), r.date); settings->setValue (key (pp, "installedMsg"), r.msg);
                                settings->saveIfNeeded(); panel.installed[k] = installedText (pp); panel.repaint();
                            });
                            pending[k] = false;
                            setState (k, "updated (" + r.date + ")", 0);
                            log (String (p.name) + " installed " + r.id + " (" + r.date + ") " + r.msg);
                        }
                        else if (err == "DISABLED") { pending[k] = false; setState (k, "beta updates paused", 1); }
                        else if (err == "FL") { setState (k, "new build waits for FL Studio to close", 2); pending[k] = true; }
                        else { pending[k] = false; setState (k, "not installed: " + err, 3); log (String (p.name) + " install failed: " + err); }
                    }
                    if (self.ok) checkSelf (self);
                    busy = false;
                }
                wait (-1);
            }
        }
        void checkSelf (const Release& r)
        {
            const String remote = fetchSelfVersion (r);
            MessageManager::callAsync ([this, remote]
            {
                panel.updater = "build " + shortId (ownBuild()) + (ownBuild() == "dev" ? String ("  (local build: never replaces itself)")
                                : remote.isEmpty() || remote.equalsIgnoreCase (ownBuild()) ? String ("  (newest)") : "  ->  " + shortId (remote));
                panel.repaint();
            });
            if (! selfUpdateWanted (remote)) return;
            if (remote == failedSelf) return;                    // (one try per new build: no download every 10 minutes after an error)
            setUpdaterLine ("updating itself to " + shortId (remote) + "...");
            log ("self-update " + ownBuild() + " -> " + remote);
            const bool showWindow = MessageManager::getInstance()->callFunctionOnMessageThread (
                [] (void* w) -> void* { return ((Window*) w)->isVisible() ? w : nullptr; }, window.get()) != nullptr;   // (the window stays open after the restart)
            const String err = prepareSelfUpdate (r, showWindow);
            if (err.isNotEmpty()) { failedSelf = remote; log ("self-update failed: " + err); setUpdaterLine ("self-update failed: " + err); return; }
            log ("self-update: restarting");
            MessageManager::callAsync ([] { JUCEApplication::getInstance()->systemRequestedQuit(); });
        }
        void setUpdaterLine (const String& t) { MessageManager::callAsync ([this, t] { panel.updater = "build " + shortId (ownBuild()) + "  -  " + t; panel.repaint(); }); }
        String failedSelf;
        Panel panel;
        std::unique_ptr<Window> window;
        Tray tray;
        std::unique_ptr<PropertiesFile> settings;
        std::atomic<bool> wantCheck { false }, wantInstall { false }, busy { false }, betaEnabled { false };
        std::atomic<bool> pending[numProducts] {};
        uint32 lastAuto = 0;
    };

    class App : public JUCEApplication
    {
    public:
        const String getApplicationName() override { return "up4date"; }
        const String getApplicationVersion() override { return "2.2.0"; }
        bool moreThanOneInstanceAllowed() override { return false; }
        void initialise (const String& cmd) override
        {
            if (cmd.contains ("--snapshot"))                       // (development: a PNG of the window, then quit)
            {
                Panel p; p.state[0] = "up to date"; p.stateColour[0] = col::green; p.state[1] = "new build waits for FL Studio to close"; p.stateColour[1] = col::amber;
                p.installed[0] = "2026-12-03 18:43  -  4GE: faster instance / editor open and close"; p.latest[0] = "2026-12-03 18:43"; p.latestMsg[0] = "4GE: faster instance / editor open and close";
                p.installed[1] = "2026-12-03 18:42  -  4GE: faster instance / editor open and close"; p.latest[1] = "2026-12-03 18:42"; p.latestMsg[1] = "4GE: faster instance / editor open and close";
                p.state[betaIndex] = "off - enable to install"; p.installed[betaIndex] = "not installed";
                p.state[3] = "up to date"; p.stateColour[3] = col::green; p.installed[3] = p.latest[3] = "2026-12-27 22:10";
                p.lastCheck = "20:01:12"; p.setAuto (true); p.setBeta (false);
                auto img = p.createComponentSnapshot (p.getLocalBounds(), true, 2.f);
                FileOutputStream os (File (cmd.fromFirstOccurrenceOf ("--snapshot", false, false).trim().unquoted()));
                if (os.openedOk()) { os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                quit(); return;
            }
            controller = std::make_unique<Controller> (cmd.contains ("--background"));
        }
        void shutdown() override { controller.reset(); }
        void anotherInstanceStarted (const String&) override { if (controller) controller->show(); }   // the desktop shortcut: open the window
        void systemRequestedQuit() override { quit(); }
    private:
        std::unique_ptr<Controller> controller;
    };
}

START_JUCE_APPLICATION (upd::App)
