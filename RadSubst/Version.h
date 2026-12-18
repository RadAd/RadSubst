#pragma once

// RadSubst's version. Change it here only: RadSubst.rc (the exe's version resource) uses it.
#define RADSUBST_VERSION_MAJOR 1
#define RADSUBST_VERSION_MINOR 0
#define RADSUBST_VERSION_PATCH 0
// A pre-release label with its hyphen, such as "-beta", added to the number (1.1.0-beta); "" for a release.
// The Windows version resource's numbers have no room for it, so they don't have it.
#define RADSUBST_VERSION_PRERELEASE ""

// About RadSubst, from its GitHub repository. Used by the About dialog and RadSubst.rc.
#define RADSUBST_DESCRIPTION "A WinUI 3 (C++/WinRT) front end for subst."
#define RADSUBST_AUTHOR "RadAd"
#define RADSUBST_COPYRIGHT "Copyright \xA9 2026 RadAd"
#define RADSUBST_REPO_URL "https://github.com/RadAd/RadSubst"
#define RADSUBST_RELEASES_URL RADSUBST_REPO_URL "/releases"
#define RADSUBST_ISSUES_URL RADSUBST_REPO_URL "/issues"

#define RADSUBST_STRINGIZE2(x) #x
#define RADSUBST_STRINGIZE(x) RADSUBST_STRINGIZE2(x)
#define RADSUBST_VERSION_STRING RADSUBST_STRINGIZE(RADSUBST_VERSION_MAJOR) "." RADSUBST_STRINGIZE(RADSUBST_VERSION_MINOR) "." RADSUBST_STRINGIZE(RADSUBST_VERSION_PATCH) RADSUBST_VERSION_PRERELEASE
