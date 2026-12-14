#pragma once

#include <string>
#include <vector>

// Thin wrapper over the Win32 APIs that subst.exe itself uses
// (QueryDosDevice / DefineDosDevice), plus persistence of "restore at login"
// mappings under HKCU\Software\RadSubst\Drives and the HKCU Run-key entry that
// re-creates them when the user signs in.
//
// All failures throw winrt::hresult_error with a human-readable message.
namespace RadSubst::Subst
{
    struct Mapping
    {
        wchar_t letter{};      // 'A'..'Z'
        std::wstring target;   // e.g. C:\work\src  or  \\server\share\dir
    };

    // Drives currently created by subst (in this logon session).
    std::vector<Mapping> QueryActive();

    // Mappings the user asked to restore at login.
    std::vector<Mapping> LoadSaved();
    void Save(Mapping const& mapping);
    void Forget(wchar_t letter);

    // Letters with no drive (real, network, or subst) and no saved mapping.
    std::vector<wchar_t> FreeLetters();

    // Equivalent of "subst X: path". Validates the path and normalises it.
    // Returns the normalised target.
    std::wstring Add(wchar_t letter, std::wstring const& path);

    // Equivalent of "subst X: /D". Refuses to touch drives that are not subst drives.
    void Remove(wchar_t letter);

    // Re-creates every saved mapping whose letter is free. Used by "--restore".
    // Returns the number of drives created.
    int RestoreSaved();

    // Adds the HKCU Run entry if any mapping is saved, removes it otherwise.
    void SyncStartupRegistration();
    bool IsStartupRegistered();

    // True when running with a full (elevated) admin token: subst drives made
    // here are invisible to the normal, non-elevated Explorer.
    bool IsElevated();
}
