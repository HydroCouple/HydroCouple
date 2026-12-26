/*!
 * \file dynamic_library.cpp
 * \brief The platform half of dynamic_library.h.
 */

#include "dynamic_library.h"

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <dlfcn.h>
#endif

namespace HydroCouple::Python
{

#if defined(_WIN32)

namespace
{

inline std::wstring widen(const std::string &utf8)
{
    if (utf8.empty())
        return {};
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(),
                                           static_cast<int>(utf8.size()), nullptr, 0);
    if (length <= 0)
        return {};
    std::wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                        wide.data(), length);
    return wide;
}

inline std::string narrow(const wchar_t *wide, int count)
{
    if (!wide || count <= 0)
        return {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide, count, nullptr, 0,
                                           nullptr, nullptr);
    if (length <= 0)
        return {};
    std::string utf8(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, count, utf8.data(), length, nullptr, nullptr);
    return utf8;
}

//! The system's text for an error code, with the code itself appended.
inline std::string describe(DWORD code)
{
    wchar_t *buffer = nullptr;
    const DWORD count = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, 0, reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    std::string text = narrow(buffer, static_cast<int>(count));
    if (buffer)
        LocalFree(buffer);
    while (!text.empty() &&
           (text.back() == '\r' || text.back() == '\n' || text.back() == ' ' ||
            text.back() == '.'))
        text.pop_back();
    const std::string number = "error " + std::to_string(static_cast<unsigned long>(code));
    return text.empty() ? number : text + " (" + number + ")";
}

//! A drive-letter or UNC path: the only kind the altered search path accepts.
inline bool isAbsolute(const std::wstring &path)
{
    if (path.size() >= 3 && path[1] == L':' && (path[2] == L'\\' || path[2] == L'/'))
        return true;
    return path.size() >= 2 && (path[0] == L'\\' || path[0] == L'/') &&
           (path[1] == L'\\' || path[1] == L'/');
}

} // namespace

void *openLibrary(const std::string &path, std::string &error)
{
    const std::wstring wide = widen(path);
    if (wide.empty())
    {
        error = "the path is empty or is not valid UTF-8";
        return nullptr;
    }
    // No dialog box for a missing dependency: the caller gets the error.
    const UINT previousMode = SetErrorMode(SEM_FAILCRITICALERRORS);
    const DWORD flags = isAbsolute(wide) ? LOAD_WITH_ALTERED_SEARCH_PATH : 0;
    HMODULE module = LoadLibraryExW(wide.c_str(), nullptr, flags);
    const DWORD code = module ? 0 : GetLastError();
    SetErrorMode(previousMode);
    if (!module)
        error = describe(code);
    return static_cast<void *>(module);
}

void *librarySymbol(void *handle, const char *name)
{
    if (!handle || !name)
        return nullptr;
    return reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(handle), name));
}

void closeLibrary(void *handle)
{
    if (handle)
        FreeLibrary(static_cast<HMODULE>(handle));
}

#else // POSIX

void *openLibrary(const std::string &path, std::string &error)
{
    if (path.empty())
    {
        error = "the path is empty";
        return nullptr;
    }
    void *handle = dlopen(path.c_str(), RTLD_LAZY);
    if (!handle)
    {
        const char *reason = dlerror();
        error = reason ? reason : "unknown error";
    }
    return handle;
}

void *librarySymbol(void *handle, const char *name)
{
    if (!handle || !name)
        return nullptr;
    return dlsym(handle, name);
}

void closeLibrary(void *handle)
{
    if (handle)
        dlclose(handle);
}

#endif

} // namespace HydroCouple::Python
