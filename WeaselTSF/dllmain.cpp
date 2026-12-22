// dllmain.cpp : Defines the entry point for the DLL application.
#include "stdafx.h"
#include "Globals.h"
#include <stdio.h>
#include <wchar.h>
#include <Windows.h>
#include <DbgHelp.h>
#include <tchar.h>

namespace {

// 仅当环境变量 WEASEL_CRASH_DUMP=1 时才安装崩溃转储过滤器。
// WeaselTSF 会加载到 Explorer、Edge、Steam 等大量宿主进程中，默认接管
// 全局未处理异常会覆盖宿主自己的崩溃处理（WER、Chromium crashpad 等），
// 因此默认关闭，仅在排障时显式开启。
constexpr DWORD kMaxDumpFiles = 20;

LPTOP_LEVEL_EXCEPTION_FILTER g_previousFilter = nullptr;
volatile LONG g_dumping = 0;
bool g_filterInstalled = false;

typedef BOOL(WINAPI* MiniDumpWriteDumpProc)(
    HANDLE hProcess,
    DWORD ProcessId,
    HANDLE hFile,
    MINIDUMP_TYPE DumpType,
    PMINIDUMP_EXCEPTION_INFORMATION ExceptionParam,
    PMINIDUMP_USER_STREAM_INFORMATION UserStreamParam,
    PMINIDUMP_CALLBACK_INFORMATION CallbackParam);

bool IsCrashDumpEnabled() {
  WCHAR value[8] = {0};
  DWORD len = GetEnvironmentVariableW(L"WEASEL_CRASH_DUMP", value, _countof(value));
  return len > 0 && len < _countof(value) && wcscmp(value, L"1") == 0;
}

// 限制转储目录中的文件数量：只保留最近 kMaxDumpFiles 个 *.dmp
void TrimDumpDirectory(const WCHAR* directory) {
  WCHAR pattern[MAX_PATH];
  if (_snwprintf_s(pattern, _countof(pattern), _TRUNCATE, L"%s\\*.dmp", directory) < 0)
    return;
  for (int attempt = 0; attempt < 32; ++attempt) {
    WIN32_FIND_DATAW data;
    HANDLE hFind = FindFirstFileW(pattern, &data);
    if (hFind == INVALID_HANDLE_VALUE)
      return;
    int count = 0;
    ULONGLONG oldestTime = ~0ULL;
    WCHAR oldestName[MAX_PATH] = {0};
    do {
      ++count;
      ULONGLONG writeTime =
          ((ULONGLONG)data.ftLastWriteTime.dwHighDateTime << 32) |
          data.ftLastWriteTime.dwLowDateTime;
      if (writeTime < oldestTime) {
        oldestTime = writeTime;
        wcsncpy_s(oldestName, _countof(oldestName), data.cFileName, _TRUNCATE);
      }
    } while (FindNextFileW(hFind, &data));
    FindClose(hFind);
    if (count <= (int)kMaxDumpFiles || oldestName[0] == 0)
      return;
    WCHAR path[MAX_PATH];
    if (_snwprintf_s(path, _countof(path), _TRUNCATE, L"%s\\%s", directory, oldestName) < 0)
      return;
    if (!DeleteFileW(path))
      return;
  }
}

void WriteCrashDump(EXCEPTION_POINTERS* pExceptionPointers) {
  WCHAR szAppName[MAX_PATH] = {0};
  WCHAR szDllName[MAX_PATH] = {0};
  WCHAR szDirectory[MAX_PATH] = {0};
  WCHAR szDateTime[20] = {0};
  WCHAR szFileName[MAX_PATH] = {0};

  SYSTEMTIME st;
  GetLocalTime(&st);
  _snwprintf_s(szDateTime, _countof(szDateTime), _TRUNCATE, L"%04d%02d%02d-%02d%02d%02d",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

  GetModuleFileNameW(NULL, szAppName, _countof(szAppName));
  const WCHAR* pszBaseName = szAppName;
  const WCHAR* slash = wcsrchr(szAppName, L'\\');
  if (slash)
    pszBaseName = slash + 1;

  GetModuleFileNameW(g_hInst, szDllName, _countof(szDllName));
  const WCHAR* pszDllBaseName = szDllName;
  slash = wcsrchr(szDllName, L'\\');
  if (slash)
    pszDllBaseName = slash + 1;

  DWORD len =
      ExpandEnvironmentStringsW(L"%TEMP%\\rime.weasel", szDirectory, _countof(szDirectory));
  if (len == 0 || len > _countof(szDirectory))
    return;

  // 构造 dump 文件名：应用程序名称-DLL名称-时间.进程号.dmp
  if (_snwprintf_s(szFileName, _countof(szFileName), _TRUNCATE, L"%s\\%s-%s-%s.%lu.dmp",
                   szDirectory, pszBaseName, pszDllBaseName, szDateTime,
                   GetCurrentProcessId()) < 0)
    return;

  // 目录不存在时创建，已存在则忽略失败
  CreateDirectoryW(szDirectory, NULL);

  HANDLE hDumpFile = CreateFileW(szFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                 FILE_ATTRIBUTE_NORMAL, NULL);
  if (hDumpFile == INVALID_HANDLE_VALUE)
    return;

  // 不静态链接 DbgHelp：只在显式开启崩溃转储时才加载，避免所有宿主进程被动加载
  // dbghelp.dll
  HMODULE hDbgHelp = GetModuleHandleW(L"dbghelp.dll");
  if (!hDbgHelp)
    hDbgHelp = LoadLibraryW(L"dbghelp.dll");

  BOOL ok = FALSE;
  if (hDbgHelp) {
    MiniDumpWriteDumpProc pMiniDumpWriteDump =
        reinterpret_cast<MiniDumpWriteDumpProc>(GetProcAddress(hDbgHelp, "MiniDumpWriteDump"));
    if (pMiniDumpWriteDump) {
      MINIDUMP_EXCEPTION_INFORMATION dumpInfo;
      dumpInfo.ThreadId = GetCurrentThreadId();
      dumpInfo.ExceptionPointers = pExceptionPointers;
      // 与目标进程相同，异常上下文指针属于本进程地址空间
      dumpInfo.ClientPointers = FALSE;
      // 附带已卸载模块与线程信息，便于分析执行已卸载代码等问题
      const MINIDUMP_TYPE dumpType =
          static_cast<MINIDUMP_TYPE>(MiniDumpWithUnloadedModules | MiniDumpWithThreadInfo);
      ok = pMiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hDumpFile, dumpType,
                              &dumpInfo, NULL, NULL);
    }
  }
  CloseHandle(hDumpFile);

  if (ok) {
    TrimDumpDirectory(szDirectory);
  } else {
    // 写入失败时不要留下 0 字节文件
    DeleteFileW(szFileName);
  }
}

LONG WINAPI _UnhandledExceptionFilter(EXCEPTION_POINTERS* pExceptionPointers) {
  // 重入保护：写转储过程中再次触发异常时直接交还系统处理
  if (InterlockedCompareExchange(&g_dumping, 1, 0) != 0)
    return EXCEPTION_CONTINUE_SEARCH;

  WriteCrashDump(pExceptionPointers);
  InterlockedExchange(&g_dumping, 0);

  // 记录后把控制权交还宿主原有过滤器（WER 或宿主自己的崩溃处理）
  LPTOP_LEVEL_EXCEPTION_FILTER previous = g_previousFilter;
  if (previous && previous != _UnhandledExceptionFilter)
    return previous(pExceptionPointers);
  return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE hInstance, DWORD dwReason, LPVOID pvReserved) {
  switch (dwReason) {
    case DLL_PROCESS_ATTACH:
      g_hInst = hInstance;
      // 默认不接管宿主进程的未处理异常；仅显式开启时安装
      if (IsCrashDumpEnabled()) {
        g_previousFilter = SetUnhandledExceptionFilter(_UnhandledExceptionFilter);
        g_filterInstalled = true;
      }
      if (!InitializeCriticalSectionAndSpinCount(&g_cs, 0))
        return FALSE;
      break;
    case DLL_PROCESS_DETACH:
      if (g_filterInstalled) {
        // 卸载前恢复原有过滤器；若期间被其他组件改写，则保持对方的设置
        LPTOP_LEVEL_EXCEPTION_FILTER current = SetUnhandledExceptionFilter(g_previousFilter);
        if (current != _UnhandledExceptionFilter)
          SetUnhandledExceptionFilter(current);
        g_filterInstalled = false;
      }
      DeleteCriticalSection(&g_cs);
      break;
  }
  return TRUE;
}
