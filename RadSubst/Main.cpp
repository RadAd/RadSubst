#include "pch.h"
#include "App.xaml.h"
#include "SubstService.h"

#include <shellapi.h>

namespace
{
    bool HasArgument(wchar_t const* wanted)
    {
        int argc = 0;
        wil::unique_hlocal_ptr<LPWSTR[]> argv{ ::CommandLineToArgvW(::GetCommandLineW(), &argc) };
        for (int i = 1; argv && i < argc; ++i)
        {
            if (_wcsicmp(argv[i], wanted) == 0)
            {
                return true;
            }
        }
        return false;
    }
}

// The XAML compiler's generated main is disabled (DISABLE_XAML_GENERATED_MAIN) so that
// "RadSubst.exe --restore" can re-create the saved drives at sign-in without ever
// starting XAML or showing a window.
int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int)
{
    if (HasArgument(L"--restore") || HasArgument(L"/restore"))
    {
        try
        {
            return RadSubst::Subst::RestoreSaved() >= 0 ? 0 : 1;
        }
        catch (...)
        {
            return 1;
        }
    }

    winrt::init_apartment(winrt::apartment_type::single_threaded);
    ::winrt::Microsoft::UI::Xaml::Application::Start(
        [](auto&&)
        {
            ::winrt::make<::winrt::RadSubst::implementation::App>();
        });
    return 0;
}
