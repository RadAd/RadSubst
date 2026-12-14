#pragma once

#include "MainWindow.g.h"

namespace winrt::RadSubst::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();
        void InitializeComponent();

        Windows::Foundation::Collections::IObservableVector<RadSubst::DriveMapping> Drives() const { return m_drives; }

        void OnAddClick(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnBrowseClick(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnRefreshClick(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
        fire_and_forget OnAboutClick(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnRemoveClick(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnMountClick(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnRestoreToggled(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnPathKeyDown(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);

    private:
        void Refresh();
        void AddDrive();
        void UpdateStartupText(bool anySaved);
        HWND WindowHandle();
        void ShowMessage(hstring const& title, hstring const& message, Microsoft::UI::Xaml::Controls::InfoBarSeverity severity);
        void ShowError(hresult_error const& error);
        static RadSubst::DriveMapping ItemFrom(Windows::Foundation::IInspectable const& sender);

        Windows::Foundation::Collections::IObservableVector<RadSubst::DriveMapping> m_drives{
            single_threaded_observable_vector<RadSubst::DriveMapping>() };
        // Only one ContentDialog can be open at a time.
        bool m_aboutOpen = false;
    };
}

namespace winrt::RadSubst::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
