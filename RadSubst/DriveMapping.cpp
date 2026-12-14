#include "pch.h"
#include "DriveMapping.h"
#if __has_include("DriveMapping.g.cpp")
#include "DriveMapping.g.cpp"
#endif

using namespace winrt::Microsoft::UI::Xaml;

namespace winrt::RadSubst::implementation
{
    DriveMapping::DriveMapping(char16_t letter, hstring const& target, bool isMounted, bool restoreAtLogin)
        : m_letter(letter), m_target(target), m_isMounted(isMounted), m_restoreAtLogin(restoreAtLogin)
    {
    }

    hstring DriveMapping::DriveName() const
    {
        wchar_t const name[]{ static_cast<wchar_t>(m_letter), L':', L'\0' };
        return hstring{ name };
    }

    hstring DriveMapping::Status() const
    {
        return m_isMounted ? L"Mounted" : L"Not mounted";
    }

    Visibility DriveMapping::MountVisibility() const
    {
        return m_isMounted ? Visibility::Collapsed : Visibility::Visible;
    }

    void DriveMapping::RestoreAtLogin(bool value)
    {
        if (m_restoreAtLogin != value)
        {
            m_restoreAtLogin = value;
            m_propertyChanged(*this, Data::PropertyChangedEventArgs{ L"RestoreAtLogin" });
        }
    }

    event_token DriveMapping::PropertyChanged(Data::PropertyChangedEventHandler const& handler)
    {
        return m_propertyChanged.add(handler);
    }

    void DriveMapping::PropertyChanged(event_token const& token) noexcept
    {
        m_propertyChanged.remove(token);
    }
}
