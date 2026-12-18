; Inno Setup script for RadSubst.
;
; It packages the files a Release or ReleaseShared build stages in dist\package\<Platform><Configuration>\RadSubst\
; (the same files as the zip), so build that configuration first:
;
;   msbuild RadSubst.sln -p:Configuration=Release -p:Platform=x64
;   iscc installer\RadSubst.iss /DPlatform=x64 /DConfiguration=Release
;
; Platform is x64 or ARM64; Configuration is Release (self-contained) or ReleaseShared (needs the Windows App
; Runtime 2.7 or a later 2.x; RadSubst offers the download if it's missing). Both default to x64 and Release.
; The installer goes to dist\, named like the zips: RadSubst-<platform>-full-setup.exe or RadSubst-<platform>-setup.exe.
;
; RadSubst installs for the current user by default (no elevation), because its saved drives and sign-in entry
; live in HKCU and subst drives belong to the session that creates them. Installing for all users is offered.

#ifndef Platform
  #define Platform "x64"
#endif
#ifndef Configuration
  #define Configuration "Release"
#endif

#if Platform != "x64" && Platform != "ARM64"
  #error Platform must be x64 or ARM64.
#endif
#if Configuration != "Release" && Configuration != "ReleaseShared"
  #error Configuration must be Release or ReleaseShared.
#endif

#define AppName "RadSubst"
#define AppExe "RadSubst.exe"
#define SourceDir AddBackslash(SourcePath) + "..\dist\package\" + Platform + Configuration + "\RadSubst\"

#if !FileExists(SourceDir + AppExe)
  #error RadSubst.exe wasn't found in the staging folder. Build the matching configuration and platform first.
#endif

; The version comes from the exe, whose version resource is made from RadSubst\Version.h.
; ProductVersion keeps a pre-release label (1.1.0-beta); the numeric version doesn't have room for it.
#define AppVersion GetStringFileInfo(SourceDir + AppExe, PRODUCT_VERSION)
#define AppVersionNumbers GetVersionNumbersString(SourceDir + AppExe)

#if Configuration == "Release"
  #define OutputSuffix "-full"
#else
  #define OutputSuffix ""
#endif

[Setup]
; Keep AppId the same for every version, platform and configuration, so each installs over the last.
AppId={{6C3B7E52-0F7A-4B5E-9C61-2D8E4A1F9B37}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
VersionInfoVersion={#AppVersionNumbers}
VersionInfoProductVersion={#AppVersionNumbers}
VersionInfoProductTextVersion={#AppVersion}
AppPublisher=RadAd
AppPublisherURL=https://github.com/RadAd/RadSubst
AppSupportURL=https://github.com/RadAd/RadSubst/issues
AppUpdatesURL=https://github.com/RadAd/RadSubst/releases
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
#if Platform == "ARM64"
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
#else
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#endif
; Windows 10 1809, the oldest the Windows App SDK supports.
MinVersion=10.0.17763
SetupIconFile=..\RadSubst\RadSubst.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
WizardStyle=modern
Compression=lzma2/ultra64
SolidCompression=yes
CloseApplications=yes
RestartApplications=no
OutputDir=..\dist
OutputBaseFilename={#AppName}-{#Platform}{#OutputSuffix}-setup

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
; runasoriginaluser: drives made from an elevated process don't show in File Explorer, so never start it elevated.
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent runasoriginaluser

[Code]
{ Uninstalling doesn't unmount anything: drives already mounted stay until sign-out, as with subst. }

const
  RunKeyPath = 'Software\Microsoft\Windows\CurrentVersion\Run';
  SavedKeyPath = 'Software\RadSubst';

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
  begin
    { The sign-in entry would point at the removed exe, so it always goes. }
    RegDeleteValue(HKEY_CURRENT_USER, RunKeyPath, 'RadSubst');

    { The saved drives are the user's data: keep them unless the user says otherwise (kept when silent). }
    if RegKeyExists(HKEY_CURRENT_USER, SavedKeyPath) and not UninstallSilent then
      if MsgBox('Also forget the drives RadSubst saved for sign-in?' + #13#10#13#10 +
                'Choose No to keep them for a later reinstall.',
                mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        RegDeleteKeyIncludingSubkeys(HKEY_CURRENT_USER, SavedKeyPath);
  end;
end;
