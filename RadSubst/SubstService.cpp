#include "pch.h"
#include "SubstService.h"

#include <algorithm>
#include <cwctype>

namespace RadSubst::Subst
{
    namespace
    {
        constexpr wchar_t SavedKeyPath[] = L"Software\\RadSubst\\Drives";
        constexpr wchar_t RunKeyPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
        constexpr wchar_t RunValueName[] = L"RadSubst";
        constexpr wchar_t DosPrefix[] = L"\\??\\";
        constexpr wchar_t UncDosPrefix[] = L"\\??\\UNC\\";

        [[noreturn]] void Fail(std::wstring const& message, HRESULT hr = E_FAIL)
        {
            throw winrt::hresult_error(hr, winrt::hstring(message));
        }

        [[noreturn]] void FailWin32(std::wstring const& context, DWORD error = ::GetLastError())
        {
            HRESULT const hr = HRESULT_FROM_WIN32(error);
            std::wstring detail{ winrt::hresult_error(hr).message() };
            while (!detail.empty() && std::iswspace(detail.back()))
            {
                detail.pop_back();
            }
            Fail(context + L" " + detail, hr);
        }

        wchar_t NormaliseLetter(wchar_t letter)
        {
            letter = static_cast<wchar_t>(std::towupper(letter));
            if (letter < L'A' || letter > L'Z')
            {
                Fail(L"Drive letter must be A-Z.", E_INVALIDARG);
            }
            return letter;
        }

        std::wstring DeviceName(wchar_t letter)
        {
            return std::wstring{ letter, L':' };
        }

        // Returns the first NT target of a DOS device, or empty if the device does not exist.
        std::wstring QueryRawTarget(wchar_t letter)
        {
            std::vector<wchar_t> buffer(32768);
            DWORD const len = ::QueryDosDeviceW(DeviceName(letter).c_str(), buffer.data(), static_cast<DWORD>(buffer.size()));
            if (len == 0)
            {
                return {};
            }
            return std::wstring{ buffer.data() };
        }

        bool StartsWith(std::wstring const& s, std::wstring_view prefix)
        {
            return s.size() >= prefix.size() && std::equal(prefix.begin(), prefix.end(), s.begin());
        }

        // Subst drives point at "\??\C:\path" or "\??\UNC\server\share"; real
        // volumes point at "\Device\HarddiskVolumeN" and network drives at
        // "\Device\LanmanRedirector\...".
        bool IsSubstTarget(std::wstring const& raw)
        {
            return StartsWith(raw, DosPrefix);
        }

        std::wstring FriendlyTarget(std::wstring const& raw)
        {
            if (StartsWith(raw, UncDosPrefix))
            {
                return L"\\\\" + raw.substr(std::size(UncDosPrefix) - 1);
            }
            if (StartsWith(raw, DosPrefix))
            {
                return raw.substr(std::size(DosPrefix) - 1);
            }
            return raw;
        }

        void NotifyShell(LONG eventId, wchar_t letter)
        {
            std::wstring root{ letter, L':', L'\\' };
            ::SHChangeNotify(eventId, SHCNF_PATHW | SHCNF_FLUSHNOWAIT, root.c_str(), nullptr);
        }

        wil::unique_hkey OpenKey(wchar_t const* path, bool create)
        {
            wil::unique_hkey key;
            LSTATUS status;
            if (create)
            {
                status = ::RegCreateKeyExW(HKEY_CURRENT_USER, path, 0, nullptr, 0, KEY_READ | KEY_WRITE, nullptr, key.put(), nullptr);
            }
            else
            {
                status = ::RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ | KEY_WRITE, key.put());
            }
            if (status == ERROR_FILE_NOT_FOUND && !create)
            {
                return {};
            }
            if (status != ERROR_SUCCESS)
            {
                FailWin32(L"Could not open the registry.", static_cast<DWORD>(status));
            }
            return key;
        }

        void SetString(HKEY key, wchar_t const* name, std::wstring const& value)
        {
            auto const bytes = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
            LSTATUS const status = ::RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<BYTE const*>(value.c_str()), bytes);
            if (status != ERROR_SUCCESS)
            {
                FailWin32(L"Could not write to the registry.", static_cast<DWORD>(status));
            }
        }

        std::wstring StartupCommand()
        {
            std::wstring path(MAX_PATH, L'\0');
            for (;;)
            {
                DWORD const len = ::GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
                if (len == 0)
                {
                    FailWin32(L"Could not find the RadSubst executable.");
                }
                if (len < path.size())
                {
                    path.resize(len);
                    break;
                }
                path.resize(path.size() * 2);
            }
            return L"\"" + path + L"\" --restore";
        }

        std::wstring Trim(std::wstring s)
        {
            auto const notSpaceOrQuote = [](wchar_t c) { return !std::iswspace(c) && c != L'"'; };
            s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpaceOrQuote));
            s.erase(std::find_if(s.rbegin(), s.rend(), notSpaceOrQuote).base(), s.end());
            return s;
        }
    }

    std::vector<Mapping> QueryActive()
    {
        std::vector<Mapping> result;
        for (wchar_t letter = L'A'; letter <= L'Z'; ++letter)
        {
            std::wstring const raw = QueryRawTarget(letter);
            if (IsSubstTarget(raw))
            {
                result.push_back({ letter, FriendlyTarget(raw) });
            }
        }
        return result;
    }

    std::vector<Mapping> LoadSaved()
    {
        std::vector<Mapping> result;
        wil::unique_hkey key = OpenKey(SavedKeyPath, false);
        if (!key)
        {
            return result;
        }

        for (DWORD index = 0;; ++index)
        {
            wchar_t name[16]{};
            DWORD nameLen = static_cast<DWORD>(std::size(name));
            DWORD type = 0;
            DWORD dataBytes = 0;
            LSTATUS status = ::RegEnumValueW(key.get(), index, name, &nameLen, nullptr, &type, nullptr, &dataBytes);
            if (status == ERROR_NO_MORE_ITEMS)
            {
                break;
            }
            if (status != ERROR_SUCCESS || type != REG_SZ || nameLen != 1)
            {
                continue; // Not one of ours; ignore.
            }

            std::wstring data(dataBytes / sizeof(wchar_t) + 1, L'\0');
            DWORD dataLen = static_cast<DWORD>(data.size() * sizeof(wchar_t));
            nameLen = static_cast<DWORD>(std::size(name));
            status = ::RegEnumValueW(key.get(), index, name, &nameLen, nullptr, &type, reinterpret_cast<BYTE*>(data.data()), &dataLen);
            if (status != ERROR_SUCCESS)
            {
                continue;
            }
            data.resize(wcsnlen(data.c_str(), data.size()));

            wchar_t const letter = static_cast<wchar_t>(std::towupper(name[0]));
            if (letter >= L'A' && letter <= L'Z' && !data.empty())
            {
                result.push_back({ letter, data });
            }
        }

        std::sort(result.begin(), result.end(), [](Mapping const& a, Mapping const& b) { return a.letter < b.letter; });
        return result;
    }

    void Save(Mapping const& mapping)
    {
        wchar_t const letter = NormaliseLetter(mapping.letter);
        wil::unique_hkey key = OpenKey(SavedKeyPath, true);
        wchar_t const name[2]{ letter, L'\0' };
        SetString(key.get(), name, mapping.target);
        SyncStartupRegistration();
    }

    void Forget(wchar_t letter)
    {
        letter = NormaliseLetter(letter);
        if (wil::unique_hkey key = OpenKey(SavedKeyPath, false))
        {
            wchar_t const name[2]{ letter, L'\0' };
            ::RegDeleteValueW(key.get(), name);
        }
        SyncStartupRegistration();
    }

    std::vector<wchar_t> FreeLetters()
    {
        DWORD const used = ::GetLogicalDrives();
        auto const saved = LoadSaved();

        std::vector<wchar_t> result;
        for (wchar_t letter = L'A'; letter <= L'Z'; ++letter)
        {
            bool const inUse = (used & (1u << (letter - L'A'))) != 0 || !QueryRawTarget(letter).empty();
            bool const reserved = std::any_of(saved.begin(), saved.end(), [&](Mapping const& m) { return m.letter == letter; });
            if (!inUse && !reserved)
            {
                result.push_back(letter);
            }
        }
        return result;
    }

    std::wstring Add(wchar_t letter, std::wstring const& path)
    {
        letter = NormaliseLetter(letter);

        std::wstring const requested = Trim(path);
        if (requested.empty())
        {
            Fail(L"Choose a folder to map.", E_INVALIDARG);
        }

        DWORD const needed = ::GetFullPathNameW(requested.c_str(), 0, nullptr, nullptr);
        if (needed == 0)
        {
            FailWin32(L"\"" + requested + L"\" is not a valid path.");
        }
        std::wstring full(needed, L'\0');
        DWORD const len = ::GetFullPathNameW(requested.c_str(), needed, full.data(), nullptr);
        full.resize(len);

        // subst rejects "C:\dir\" but accepts "C:\"; keep a trailing slash only on a root.
        while (full.size() > 3 && (full.back() == L'\\' || full.back() == L'/'))
        {
            full.pop_back();
        }

        DWORD const attributes = ::GetFileAttributesW(full.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES)
        {
            FailWin32(L"Cannot use \"" + full + L"\".");
        }
        if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        {
            Fail(L"\"" + full + L"\" is a file, not a folder.", E_INVALIDARG);
        }

        if (!QueryRawTarget(letter).empty())
        {
            Fail(L"Drive " + DeviceName(letter) + L" is already in use.", HRESULT_FROM_WIN32(ERROR_ALREADY_ASSIGNED));
        }

        if (!::DefineDosDeviceW(0, DeviceName(letter).c_str(), full.c_str()))
        {
            FailWin32(L"Could not create drive " + DeviceName(letter) + L".");
        }

        NotifyShell(SHCNE_DRIVEADD, letter);
        return full;
    }

    void Remove(wchar_t letter)
    {
        letter = NormaliseLetter(letter);

        std::wstring const raw = QueryRawTarget(letter);
        if (raw.empty())
        {
            return; // Already gone.
        }
        if (!IsSubstTarget(raw))
        {
            Fail(L"Drive " + DeviceName(letter) + L" is not a subst drive; RadSubst will not remove it.", E_ACCESSDENIED);
        }

        DWORD const flags = DDD_REMOVE_DEFINITION | DDD_EXACT_MATCH_ON_REMOVE | DDD_RAW_TARGET_PATH;
        if (!::DefineDosDeviceW(flags, DeviceName(letter).c_str(), raw.c_str()))
        {
            FailWin32(L"Could not remove drive " + DeviceName(letter) + L".");
        }

        NotifyShell(SHCNE_DRIVEREMOVED, letter);
    }

    int RestoreSaved()
    {
        int created = 0;
        for (Mapping const& mapping : LoadSaved())
        {
            if (!QueryRawTarget(mapping.letter).empty())
            {
                continue; // Already mapped (or taken by a real drive).
            }
            try
            {
                Add(mapping.letter, mapping.target);
                ++created;
            }
            catch (winrt::hresult_error const&)
            {
                // Target folder may be temporarily unavailable (e.g. network share). Keep going.
            }
        }
        return created;
    }

    void SyncStartupRegistration()
    {
        bool const wanted = !LoadSaved().empty();
        if (wanted)
        {
            wil::unique_hkey key = OpenKey(RunKeyPath, true);
            SetString(key.get(), RunValueName, StartupCommand());
        }
        else if (wil::unique_hkey key = OpenKey(RunKeyPath, false))
        {
            ::RegDeleteValueW(key.get(), RunValueName);
        }
    }

    bool IsStartupRegistered()
    {
        wil::unique_hkey key = OpenKey(RunKeyPath, false);
        return key && ::RegQueryValueExW(key.get(), RunValueName, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
    }

    bool IsElevated()
    {
        wil::unique_handle token;
        if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, token.put()))
        {
            return false;
        }
        TOKEN_ELEVATION_TYPE type{};
        DWORD size = 0;
        if (!::GetTokenInformation(token.get(), TokenElevationType, &type, sizeof(type), &size))
        {
            return false;
        }
        return type == TokenElevationTypeFull;
    }
}
