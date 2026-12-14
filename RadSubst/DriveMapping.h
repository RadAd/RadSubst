#pragma once

#include "DriveMapping.g.h"

namespace winrt::RadSubst::implementation
{
    struct DriveMapping : DriveMappingT<DriveMapping>
    {
        DriveMapping(char16_t letter, hstring const& target, bool isMounted, bool restoreAtLogin);

        hstring DriveName() const;
        hstring Target() const { return m_target; }
        bool IsMounted() const noexcept { return m_isMounted; }
        hstring Status() const;
        Microsoft::UI::Xaml::Visibility MountVisibility() const;

        bool RestoreAtLogin() const noexcept { return m_restoreAtLogin; }
        void RestoreAtLogin(bool value);

        event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(event_token const& token) noexcept;

    private:
        char16_t m_letter;
        hstring m_target;
        bool m_isMounted;
        bool m_restoreAtLogin;
        event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}

namespace winrt::RadSubst::factory_implementation
{
    struct DriveMapping : DriveMappingT<DriveMapping, implementation::DriveMapping>
    {
    };
}
