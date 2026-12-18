#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "SubstService.h"
#include "Version.h"

#include <algorithm>
#include <map>

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Windows::Foundation;

namespace Subst = ::RadSubst::Subst;

namespace winrt::RadSubst::implementation
{
    MainWindow::MainWindow()
    {
        // Xaml objects should not call InitializeComponent during construction.
        // See https://github.com/microsoft/cppwinrt/tree/master/nuget#initializecomponent
    }

    void MainWindow::InitializeComponent()
    {
        MainWindowT::InitializeComponent();

        ExtendsContentIntoTitleBar(true);
        SetTitleBar(AppTitleBar());

        // The exe's icon (RadSubst.rc) for the taskbar and Alt+Tab. Shared icons are freed by the system.
        if (auto const icon = static_cast<HICON>(::LoadImageW(::GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED)))
        {
            AppWindow().SetIcon(winrt::Microsoft::UI::GetIconIdFromIcon(icon));
        }

        // Size the window for the current monitor's DPI.
        UINT const dpi = ::GetDpiForWindow(WindowHandle());
        double const scale = dpi ? dpi / 96.0 : 1.0;
        AppWindow().Resize({ static_cast<int32_t>(960 * scale), static_cast<int32_t>(640 * scale) });

        ElevatedBar().IsOpen(Subst::IsElevated());

        // Keep the Run entry pointing at wherever this exe now lives.
        try
        {
            Subst::SyncStartupRegistration();
        }
        catch (hresult_error const& e)
        {
            ShowError(e);
        }

        // Pick up drives created or removed elsewhere (e.g. subst in a console)
        // whenever the user switches back to this window.
        Activated([weak = get_weak()](IInspectable const&, WindowActivatedEventArgs const& args)
        {
            if (args.WindowActivationState() != WindowActivationState::Deactivated)
            {
                if (auto self = weak.get())
                {
                    self->Refresh();
                }
            }
        });

        Refresh();
    }

    HWND MainWindow::WindowHandle()
    {
        HWND hwnd{};
        check_hresult(this->m_inner.as<::IWindowNative>()->get_WindowHandle(&hwnd));
        return hwnd;
    }

    void MainWindow::Refresh()
    {
        struct Row
        {
            std::wstring target;
            bool mounted = false;
            bool saved = false;

            bool operator==(Row const&) const = default;
        };

        std::map<wchar_t, Row> rows;
        std::vector<wchar_t> free;
        try
        {
            for (auto const& m : Subst::QueryActive())
            {
                rows[m.letter] = { m.target, true, false };
            }
            for (auto const& m : Subst::LoadSaved())
            {
                auto& row = rows[m.letter];
                if (!row.mounted)
                {
                    row.target = m.target;
                }
                row.saved = true;
            }
            free = Subst::FreeLetters();
        }
        catch (hresult_error const& e)
        {
            ShowError(e);
            return;
        }

        // Only rebuild the list when something actually changed, so refreshing
        // on window activation does not flicker or reset scroll position.
        bool same = m_drives.Size() == rows.size();
        if (same)
        {
            uint32_t i = 0;
            for (auto const& [letter, row] : rows)
            {
                auto const item = m_drives.GetAt(i++);
                Row const existing{ std::wstring{ item.Target() }, item.IsMounted(), item.RestoreAtLogin() };
                if (static_cast<wchar_t>(item.DriveName()[0]) != letter || !(existing == row))
                {
                    same = false;
                    break;
                }
            }
        }
        if (!same)
        {
            m_drives.Clear();
            for (auto const& [letter, row] : rows)
            {
                m_drives.Append(RadSubst::DriveMapping(static_cast<char16_t>(letter), hstring{ row.target }, row.mounted, row.saved));
            }
        }

        EmptyState().Visibility(rows.empty() ? Visibility::Visible : Visibility::Collapsed);

        // Rebuild the letter list, keeping the user's choice if it is still free.
        hstring previous;
        if (auto selected = LetterBox().SelectedItem())
        {
            previous = unbox_value<hstring>(selected);
        }
        auto items = LetterBox().Items();
        items.Clear();
        int32_t selectIndex = -1;
        for (wchar_t letter : free)
        {
            wchar_t const name[]{ letter, L':', L'\0' };
            hstring const text{ name };
            if (text == previous)
            {
                selectIndex = static_cast<int32_t>(items.Size());
            }
            items.Append(box_value(text));
        }
        if (selectIndex < 0 && items.Size() > 0)
        {
            selectIndex = static_cast<int32_t>(items.Size()) - 1; // Default to the highest free letter.
        }
        LetterBox().SelectedIndex(selectIndex);

        UpdateStartupText(std::any_of(rows.begin(), rows.end(), [](auto const& r) { return r.second.saved; }));
    }

    void MainWindow::UpdateStartupText(bool anySaved)
    {
        StartupText().Text(anySaved
            ? L"Drives with \"At sign-in\" turned on are re-created automatically when you sign in to Windows."
            : L"Turn on \"At sign-in\" for a drive to re-create it automatically when you sign in to Windows.");
    }

    void MainWindow::AddDrive()
    {
        auto const selected = LetterBox().SelectedItem();
        if (!selected)
        {
            ShowMessage(L"No drive letter", L"Every drive letter is in use. Remove a drive first.", InfoBarSeverity::Warning);
            return;
        }
        wchar_t const letter = unbox_value<hstring>(selected)[0];

        try
        {
            std::wstring const target = Subst::Add(letter, std::wstring{ PathBox().Text() });
            bool const restore = unbox_value_or<bool>(RestoreCheck().IsChecked(), false);
            if (restore)
            {
                Subst::Save({ letter, target });
            }

            std::wstring message = std::wstring{ letter } + L": now points to " + target + L".";
            ShowMessage(L"Drive added", hstring{ message }, InfoBarSeverity::Success);
            PathBox().Text(L"");
            LetterBox().SelectedIndex(-1);
        }
        catch (hresult_error const& e)
        {
            ShowError(e);
        }
        Refresh();
    }

    void MainWindow::OnAddClick(IInspectable const&, RoutedEventArgs const&)
    {
        AddDrive();
    }

    void MainWindow::OnPathKeyDown(IInspectable const&, Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args)
    {
        if (args.Key() == Windows::System::VirtualKey::Enter)
        {
            args.Handled(true);
            AddDrive();
        }
    }

    void MainWindow::OnBrowseClick(IInspectable const&, RoutedEventArgs const&)
    {
        try
        {
            auto dialog = create_instance<::IFileOpenDialog>(CLSID_FileOpenDialog);

            FILEOPENDIALOGOPTIONS options{};
            check_hresult(dialog->GetOptions(&options));
            check_hresult(dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST));
            check_hresult(dialog->SetTitle(L"Choose the folder for the new drive"));
            check_hresult(dialog->SetOkButtonLabel(L"Select folder"));

            hstring const current = PathBox().Text();
            if (!current.empty())
            {
                com_ptr<::IShellItem> start;
                if (SUCCEEDED(::SHCreateItemFromParsingName(current.c_str(), nullptr, IID_PPV_ARGS(start.put()))))
                {
                    dialog->SetFolder(start.get());
                }
            }

            HRESULT const hr = dialog->Show(WindowHandle());
            if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
            {
                return;
            }
            check_hresult(hr);

            com_ptr<::IShellItem> result;
            check_hresult(dialog->GetResult(result.put()));
            wil::unique_cotaskmem_string path;
            check_hresult(result->GetDisplayName(SIGDN_FILESYSPATH, &path));
            PathBox().Text(path.get());
        }
        catch (hresult_error const& e)
        {
            ShowError(e);
        }
    }

    void MainWindow::OnRefreshClick(IInspectable const&, RoutedEventArgs const&)
    {
        StatusBar().IsOpen(false);
        Refresh();
    }

    fire_and_forget MainWindow::OnAboutClick(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_aboutOpen)
        {
            co_return;
        }
        auto strong = get_strong();
        m_aboutOpen = true;
        auto reset = wil::scope_exit([this] { m_aboutOpen = false; });
        ContentDialog dialog;
        dialog.XamlRoot(Content().XamlRoot());
        dialog.Title(box_value(L"About RadSubst"));

        StackPanel panel;
        panel.Spacing(4);
        auto addText = [&](hstring const& text, Thickness margin = {})
        {
            TextBlock block;
            block.Text(text);
            block.TextWrapping(TextWrapping::Wrap);
            block.IsTextSelectionEnabled(true);
            block.Margin(margin);
            panel.Children().Append(block);
        };
        auto addLink = [&](hstring const& text, hstring const& url)
        {
            HyperlinkButton link;
            link.Content(box_value(text));
            link.NavigateUri(Uri(url));
            link.Padding(ThicknessHelper::FromLengths(0, 2, 0, 2));
            ToolTipService::SetToolTip(link, box_value(url));
            panel.Children().Append(link);
        };
        addText(L"Version " RADSUBST_VERSION_STRING);
        addText(L"" RADSUBST_DESCRIPTION, ThicknessHelper::FromLengths(0, 8, 0, 0));
        addText(L"" RADSUBST_COPYRIGHT, ThicknessHelper::FromLengths(0, 0, 0, 8));
        addLink(L"GitHub repository", L"" RADSUBST_REPO_URL);
        addLink(L"Releases and downloads", L"" RADSUBST_RELEASES_URL);
        addLink(L"Report an issue", L"" RADSUBST_ISSUES_URL);
        dialog.Content(panel);
        dialog.CloseButtonText(L"OK");
        dialog.DefaultButton(ContentDialogButton::Close);
        co_await dialog.ShowAsync();
    }

    RadSubst::DriveMapping MainWindow::ItemFrom(IInspectable const& sender)
    {
        if (auto element = sender.try_as<FrameworkElement>())
        {
            return element.DataContext().try_as<RadSubst::DriveMapping>();
        }
        return nullptr;
    }

    void MainWindow::OnRemoveClick(IInspectable const& sender, RoutedEventArgs const&)
    {
        auto const item = ItemFrom(sender);
        if (!item)
        {
            return;
        }
        wchar_t const letter = static_cast<wchar_t>(item.DriveName()[0]);
        try
        {
            Subst::Remove(letter);
            if (item.RestoreAtLogin())
            {
                Subst::Forget(letter);
            }
            ShowMessage(L"Drive removed", item.DriveName() + L" has been removed.", InfoBarSeverity::Informational);
        }
        catch (hresult_error const& e)
        {
            ShowError(e);
        }
        Refresh();
    }

    void MainWindow::OnMountClick(IInspectable const& sender, RoutedEventArgs const&)
    {
        auto const item = ItemFrom(sender);
        if (!item)
        {
            return;
        }
        try
        {
            Subst::Add(static_cast<wchar_t>(item.DriveName()[0]), std::wstring{ item.Target() });
            ShowMessage(L"Drive mounted", item.DriveName() + L" now points to " + item.Target() + L".", InfoBarSeverity::Success);
        }
        catch (hresult_error const& e)
        {
            ShowError(e);
        }
        Refresh();
    }

    void MainWindow::OnRestoreToggled(IInspectable const& sender, RoutedEventArgs const&)
    {
        auto const toggle = sender.try_as<ToggleSwitch>();
        auto const item = ItemFrom(sender);
        if (!toggle || !item)
        {
            return;
        }

        bool const wanted = toggle.IsOn();
        if (item.RestoreAtLogin() == wanted)
        {
            return; // Change came from data binding, not the user.
        }

        wchar_t const letter = static_cast<wchar_t>(item.DriveName()[0]);
        try
        {
            if (wanted)
            {
                Subst::Save({ letter, std::wstring{ item.Target() } });
            }
            else
            {
                Subst::Forget(letter);
            }
            item.RestoreAtLogin(wanted);
        }
        catch (hresult_error const& e)
        {
            toggle.IsOn(item.RestoreAtLogin());
            ShowError(e);
            return;
        }

        // A drive that is neither mounted nor saved no longer exists; drop it.
        if (!wanted && !item.IsMounted())
        {
            Refresh();
        }
        else
        {
            UpdateStartupText(std::any_of(begin(m_drives), end(m_drives), [](auto const& d) { return d.RestoreAtLogin(); }));
        }
    }

    void MainWindow::ShowMessage(hstring const& title, hstring const& message, InfoBarSeverity severity)
    {
        StatusBar().Title(title);
        StatusBar().Message(message);
        StatusBar().Severity(severity);
        StatusBar().IsOpen(true);
    }

    void MainWindow::ShowError(hresult_error const& error)
    {
        ShowMessage(L"Something went wrong", error.message(), InfoBarSeverity::Error);
    }
}
