module;
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <unistd.h>
#include <sys/wait.h>

// **An implementation unit of the module that declared** Platform, not of the Wayland layer. A
// class member belongs to the module its class was declared in and must be defined there, so the
// bodies of Platform:: live here whatever platform supplies them.
module ClaFi.Core.Context.FormContext;

import ClaFi.Platform.Wayland.FormWindow;
import ClaFi.Platform.Wayland.Window;
import ClaFi.Platform.Wayland.Display;
import ClaFi.Platform.Linux.Appearance;
import ClaFi.Platform.Linux.Diagnostic;
import ClaFi.Platform.Linux.FileChooser;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Dom_StdSerializers;

import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        using PlatformImplementation::Wayland::DisplayManager;

        // What the desktop layer calls when the mode it reads has moved.
        void announceSystemColorMode()
        {
            Platform::events().emit<SystemColorModeEvent>();
        }

        // **The display the platform holds**, for the statics here, which have no object in hand. A
        // static asked while none stands is a broken order - see DisplayManager::standing.
        [[nodiscard]] DisplayManager& standingDisplay()
        {
            DisplayManager* display = DisplayManager::standing();
            if (display == nullptr)
                noReach("Platform: no display stands - asked outside the platform's life");

            return *display;
        }
    }

    // **The desktop-file shape**: the two names joined by a dot, spaces dropped, so that a
    // .desktop entry can be named the same and match.
    void Platform::setApplicationId(std::wstring_view publisher, std::wstring_view name)
    {
        std::string appId = toUtf8(publisher) + "." + toUtf8(name);
        std::erase(appId, ' ');
        standingDisplay().setAppId(std::move(appId));
    }

    // **A window's place is not the client's to store.** There is no global coordinate space to
    // write down and none to restore into: a compositor that remembers where a window was keeps the
    // rectangle itself, against an opaque session id the client persists and hands back - the
    // one value here that belongs to the application rather than to a form. What a form's own
    // section keeps is what a client can restore by itself: its ordinary size in surface pixels,
    // scale-independent, and whether it stood maximized.
    Dom::Dt::Section Platform::createFormsConfigSchema(FormNames formNames)
    {
        Dom::Dt::Section forms{ Dom::Dt::Value{ L"Session", L"" } };
        for (const std::wstring_view formName : formNames)
        {
            forms.children.push_back(std::make_unique<Dom::Dt::Section>(
                formName,
                Dom::Dt::Value{ L"Width", 0 },
                Dom::Dt::Value{ L"Height", 0 },
                Dom::Dt::Value{ L"Maximized", false }));
        }
        return forms;
    }

    // The session is asked for here, on the first form restored, with whatever id the config
    // holds; the window is named to it by its first placement.
    void Platform::restoreFormPlacement(Dom::Section& forms, std::wstring_view name, IForm& form)
    {
        using PlatformImplementation::Wayland::FormWindow;

        const std::wstring sessionId = (forms / L"Session").get<std::wstring>();
        standingDisplay().openSession(toUtf8(sessionId));

        const Dom::Section& storage = forms.childSection(name);
        auto& window = static_cast<FormWindow&>(form.wnd_window());
        window.setSessionName(toUtf8(name));
        const IntSize size = { (storage / L"Width").get<int>(), (storage / L"Height").get<int>() };
        if (size.x > 0 && size.y > 0)
            window.setRememberedPlacement({ size, (storage / L"Maximized").get<bool>() });
    }

    void Platform::storeFormPlacement(Dom::Section& forms, std::wstring_view name, const IForm& form)
    {
        using PlatformImplementation::Wayland::FormWindow;
        using PlatformImplementation::Wayland::RememberedPlacement;

        (forms / L"Session").set(fromUtf8(standingDisplay().sessionId()));

        Dom::Section& storage = forms.childSection(name);
        const auto& window = static_cast<const FormWindow&>(form.wnd_window());
        const RememberedPlacement placement = window.rememberedPlacement();
        (storage / L"Width").set(placement.size.x);
        (storage / L"Height").set(placement.size.y);
        (storage / L"Maximized").set(placement.maximized);
    }

    // **A window that was already up when storing was allowed.** Nothing asked the compositor for a
    // session while there was nowhere to write its id, so the session is asked for here instead,
    // and the window is added to it rather than restored from it: restore_toplevel is refused
    // once the surface has been committed, add_toplevel is not, and the compositor keeps the
    // state of what it has been given from the moment it is given it. The id is waited for
    // because the store that follows writes it.
    void Platform::addFormToSession(std::wstring_view name, IForm& form)
    {
        using PlatformImplementation::Wayland::FormWindow;

        DisplayManager& manager = standingDisplay();
        if (!manager.session())
        {
            manager.openSession({});
            manager.awaitSessionId();
        }
        static_cast<FormWindow&>(form.wnd_window()).addToSession(toUtf8(name));
    }

    // **The name is the key's, not the layout's.** A key code here is a Win32 virtual key, and a
    // letter's is the Latin letter on the key whatever layout is active - see Keyboard - so the
    // shortcut Ctrl+C is spelled with a C under a Cyrillic layout too. Win32 spells it with the
    // layout's letter, which is the one thing here that reads differently between the two.
    std::wstring Platform::keyName(const KeyCode key)
    {
        namespace VirtualKey = PlatformImplementation::Wayland::VirtualKey;

        if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))
            return { static_cast<wchar_t>(key) };

        constexpr KeyCode k_functionKeys = 24;
        constexpr KeyCode k_numpadDigits = 10;
        if (key >= VirtualKey::F1 && key < VirtualKey::F1 + k_functionKeys)
            return L"F" + std::to_wstring(key - VirtualKey::F1 + 1);
        if (key >= VirtualKey::Numpad0 && key < VirtualKey::Numpad0 + k_numpadDigits)
            return L"Num " + std::to_wstring(key - VirtualKey::Numpad0);

        switch (key)
        {
        case Keys::BackSpace:
            return L"Backspace";
        case Keys::Tab:
            return L"Tab";
        case Keys::Return:
            return L"Enter";
        case Keys::Shift:
            return L"Shift";
        case Keys::Ctrl:
            return L"Ctrl";
        case Keys::Alt:
            return L"Alt";
        case Keys::Escape:
            return L"Esc";
        case Keys::Space:
            return L"Space";
        case Keys::Prior:
            return L"Page Up";
        case Keys::Next:
            return L"Page Down";
        case Keys::End:
            return L"End";
        case Keys::Home:
            return L"Home";
        case Keys::Left:
            return L"Left";
        case Keys::Up:
            return L"Up";
        case Keys::Right:
            return L"Right";
        case Keys::Down:
            return L"Down";
        case Keys::Delete:
            return L"Delete";
        case VirtualKey::Clear:
            return L"Clear";
        case VirtualKey::Pause:
            return L"Pause";
        case VirtualKey::CapsLock:
            return L"Caps Lock";
        case VirtualKey::Print:
            return L"Print Screen";
        case Keys::Insert:
            return L"Insert";
        case VirtualKey::Help:
            return L"Help";
        case VirtualKey::Applications:
            return L"Menu";
        case VirtualKey::Multiply:
            return L"Num *";
        case VirtualKey::Add:
            return L"Num +";
        case VirtualKey::Separator:
            return L"Separator";
        case VirtualKey::Subtract:
            return L"Num -";
        case VirtualKey::Decimal:
            return L"Num .";
        case VirtualKey::Divide:
            return L"Num /";
        case VirtualKey::NumLock:
            return L"Num Lock";
        case VirtualKey::ScrollLock:
            return L"Scroll Lock";
        case VirtualKey::Oem1:
            return L";";
        case VirtualKey::OemPlus:
            return L"=";
        case VirtualKey::OemComma:
            return L",";
        case VirtualKey::OemMinus:
            return L"-";
        case VirtualKey::OemPeriod:
            return L".";
        case VirtualKey::Oem2:
            return L"/";
        case VirtualKey::Oem3:
            return L"`";
        case VirtualKey::Oem4:
            return L"[";
        case VirtualKey::Oem5:
            return L"\\";
        case VirtualKey::Oem6:
            return L"]";
        case VirtualKey::Oem7:
            return L"'";
        default:
            return {};
        }
    }

    // As of the keyboard's last word. A client is told which modifiers are held as part of being
    // given the keyboard and on every change while it has it, and nothing while it does not - so
    // this is exact while a window of this client is being typed into and empty otherwise.
    KeyModifiers Platform::keyModifiers()
    {
        return standingDisplay().keyModifiers();
    }

    MilliSeconds Platform::doubleClickTime()
    {
        return { 400u };
    }

    // No protocol carries this. A desktop bell belongs to the sound daemon, which is reached
    // through the session bus rather than through the display server.
    void Platform::beep(Frequency, MilliSeconds)
    {
    }

    // **One, always.** Scale is per-surface here and arrives on the surface that landed on a
    // monitor, so there is no global answer - and a form that has a window reads its own.
    ScaleFactor Platform::globalScaleFactor()
    {
        return 1.0f;
    }

    // The rate every toolkit settles on, there being no protocol that publishes one.
    MilliSeconds Platform::caretBlinkTime()
    {
        return { 530 };
    }

    // CLOCK_PROCESS_CPUTIME_ID counts every thread of this process, kernel time included, which is
    // the same quantity Windows sums two FILETIMEs for.
    std::chrono::nanoseconds Platform::processCpuTime()
    {
        timespec cpuTime{};
        if (::clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpuTime) != 0)
            return {};

        return std::chrono::seconds{ cpuTime.tv_sec } + std::chrono::nanoseconds{ cpuTime.tv_nsec };
    }

    // The shape is the seat's to show, the pointer being the seat's - see DisplayManager::setCursor
    // for what it does when there is no pointer over a window of this client.
    void Platform::setCursor(CursorShape value)
    {
        standingDisplay().setCursor(value);
    }

    // The shape the seat is shown, a resize edge's included, as the protocol numbers it.
    Cursor Platform::cursor()
    {
        return { standingDisplay().cursorShape() };
    }

    void Platform::setCursor(Cursor value)
    {
        standingDisplay().setCursorShape(static_cast<std::uint32_t>(value.value));
    }

    // A cursor is drawn by the compositor from a name, and its size and hotspot are never sent to
    // the client. These are the sizes a theme conventionally uses, which is what a caller laying
    // out around the pointer needs and all it can be given.
    CursorInfo Platform::getCursorInfo(CursorShape value)
    {
        switch (value)
        {
        case CursorShape::IBeam:
            return { .size = { 24, 24 }, .hotSpot = { 12, 12 } };
        case CursorShape::Hand:
            return { .size = { 24, 24 }, .hotSpot = { 10, 5 } };
        case CursorShape::Wait:
            return { .size = { 24, 24 }, .hotSpot = { 12, 12 } };
        default:
            return { .size = { 24, 24 }, .hotSpot = { 5, 5 } };
        }
    }

    // **Twice forked**, so the child is reparented to init and there is no zombie for this process
    // to reap. A UI process that waits on a document viewer is a UI process that has stopped.
    void Platform::shellExecute(const IForm*, const std::wstring_view file,
        const std::wstring_view params)
    {
        const std::string target = toUtf8(file);
        const std::string arguments = toUtf8(params);

        const pid_t outer = ::fork();
        if (!PlatformImplementation::Linux::check(outer >= 0))
            return;

        if (outer == 0)
        {
            if (::fork() == 0)
            {
                if (arguments.empty())
                    ::execlp("xdg-open", "xdg-open", target.c_str(), nullptr);
                else
                    ::execlp("xdg-open", "xdg-open", target.c_str(), arguments.c_str(), nullptr);
                ::_exit(127);
            }
            ::_exit(0);
        }

        int status = 0;
        ::waitpid(outer, &status, 0);
    }

    void Platform::openFolder(const IForm* form, const std::filesystem::path& folder,
        std::span<const std::filesystem::path>)
    {
        shellExecute(form, folder.wstring());
    }

    namespace
    {
        using PlatformImplementation::Linux::FileChooserAction;

        // **The portal's file chooser**, parented by the form's toplevel where the compositor exports
        // one. The answer comes over the session bus whenever the dialog is closed, so the loop runs
        // until it does, with the bus among what it sleeps on - the source only wakes it, and the
        // request reads its own socket after every pass.
        [[nodiscard]] std::optional<std::filesystem::path> chooseFile(const IForm* form,
            const std::wstring_view title, const FileChooserAction action,
            const std::filesystem::path& startFolder, const std::wstring_view suggestedName)
        {
            using PlatformImplementation::Linux::FileChooserRequest;
            using PlatformImplementation::Wayland::ExportedToplevel;
            using PlatformImplementation::Wayland::PollSource;
            using PlatformImplementation::Wayland::Window;

            constexpr std::string_view k_parentPrefix = "wayland:";

            DisplayManager& display = standingDisplay();
            std::optional<ExportedToplevel> exported;
            if (form)
            {
                const auto& window = static_cast<const Window&>(form->wnd_window());
                if (window.isToplevelRole())
                    exported.emplace(display, window.surface());
            }
            std::string parentWindow;
            if (exported && !exported->handle().empty())
                parentWindow = std::string{ k_parentPrefix } + exported->handle();

            FileChooserRequest request{ parentWindow, toUtf8(title), action, startFolder,
                toUtf8(suggestedName) };
            if (request.settled())
                return std::nullopt;
            const PollSource bus{ display, request.fd(), []() {
            } };
            while (!request.settled() && !display.quitRequested())
            {
                display.dispatchPending();
                display.waitForEvent();
                request.dispatch();
            }
            return request.answer();
        }
    }

    std::optional<std::filesystem::path> Platform::pickFolder(const IForm* form,
        const std::wstring_view title, const std::filesystem::path& startFolder)
    {
        return chooseFile(form, title, FileChooserAction::PickFolder, startFolder, {});
    }

    std::optional<std::filesystem::path> Platform::pickSaveFile(const IForm* form,
        const std::wstring_view title, const std::wstring_view suggestedName)
    {
        return chooseFile(form, title, FileChooserAction::SaveFile, {}, suggestedName);
    }

    std::wstring Platform::appDataPath()
    {
        if (const char* configHome = std::getenv("XDG_CONFIG_HOME"))
            if (*configHome)
                return fromUtf8(configHome) + L"/";

        if (const char* home = std::getenv("HOME"))
            return fromUtf8(home) + L"/.config/";

        return L"./";
    }

    // The folder user-dirs.dirs names as XDG_DOCUMENTS_DIR - a quoted path with $HOME as its one
    // variable - and ~/Documents where the file names none.
    std::wstring Platform::documentsPath()
    {
        const char* home = std::getenv("HOME");
        if (!home || !*home)
            return {};

        constexpr std::string_view k_key = "XDG_DOCUMENTS_DIR=";
        constexpr std::string_view k_homeVariable = "$HOME";
        std::ifstream userDirs{ toUtf8(appDataPath()).append("user-dirs.dirs") };
        std::string line;
        while (std::getline(userDirs, line))
        {
            if (!line.starts_with(k_key))
                continue;
            std::string value = line.substr(k_key.size());
            std::erase(value, '"');
            if (value.starts_with(k_homeVariable))
                value.replace(0, k_homeVariable.size(), home);
            if (!value.empty())
                return fromUtf8(value) + L"/";
        }

        return fromUtf8(home) + L"/Documents/";
    }

    std::wstring Platform::executablePath()
    {
        std::error_code error;
        const std::filesystem::path executable =
            std::filesystem::read_symlink("/proc/self/exe", error);
        if (error)
            return {};
        return fromUtf8(executable.native());
    }

    std::wstring Platform::executableDirectory()
    {
        std::error_code error;
        const std::filesystem::path executable =
            std::filesystem::read_symlink("/proc/self/exe", error);
        if (error)
            return {};
        return fromUtf8(executable.parent_path().native()) + L"/";
    }

    void Platform::debugOutput(const std::wstring_view line)
    {
        std::string text = toUtf8(line);
        text.push_back('\n');
        std::fputs(text.c_str(), stderr);
    }

    // **The portal's answer**, read over the session bus. The handler is named ahead of the first
    // read, which is what subscribes to the changes.
    ColorMode Platform::systemColorMode()
    {
        PlatformImplementation::Linux::setAppearanceHandler(announceSystemColorMode);
        return PlatformImplementation::Linux::desktopColorMode();
    }
}
