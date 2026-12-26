/*!
 * \file dynamic_library.h
 * \brief Opening a component library and finding its entry points, on POSIX
 *        (dlopen) and on Windows (LoadLibraryExW).
 *
 * The bindings' loader is written once against these three functions. Paths
 * and error messages are UTF-8 on both platforms. The definitions are in
 * src/dynamic_library.cpp, a translation unit of its own, so that
 * <windows.h> and its macros never reach the interface headers or the
 * generated binding code.
 */

#ifndef HYDROCOUPLE_PYTHON_DYNAMIC_LIBRARY_H
#define HYDROCOUPLE_PYTHON_DYNAMIC_LIBRARY_H

#include <string>

namespace HydroCouple::Python
{

/*!
 * \brief Opens a shared library.
 * \param path UTF-8 path to the library.
 * \param[out] error why it could not be opened; untouched on success.
 * \returns a handle for librarySymbol() and closeLibrary(), or nullptr.
 *
 * On Windows a library given by an absolute path has its own dependencies
 * looked for in its own folder first, so a component can ship the DLLs it
 * needs beside it.
 */
void *openLibrary(const std::string &path, std::string &error);

//! The address of an exported function, or nullptr when the library has none by that name.
void *librarySymbol(void *handle, const char *name);

//! Closes a library opened with openLibrary(). Nothing from it may be used afterwards.
void closeLibrary(void *handle);

} // namespace HydroCouple::Python

#endif // HYDROCOUPLE_PYTHON_DYNAMIC_LIBRARY_H
