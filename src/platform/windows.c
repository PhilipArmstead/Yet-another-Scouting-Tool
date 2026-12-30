// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "platform.h"


// Logging
#include <stdio.h>
#include <string.h>
#include <windows.h>


static void writeToConsole(const char *message, const LogLevel colour, HANDLE consoleHandle) {
	if (consoleHandle == INVALID_HANDLE_VALUE) {
		fprintf(stderr, "%s", message);
		printf("\n");
		return;
	}

	// Fatal, error, warn, info, debug
	static uint8_t levels[5] = {64, 4, 6, 2, 8};
	SetConsoleTextAttribute(consoleHandle, levels[colour]);

	OutputDebugStringA(message);

	const DWORD length = (DWORD)strlen(message);
	WriteConsoleA(consoleHandle, message, length, NULL, NULL);
}

void platform_consoleWrite(const char *message, const LogLevel colour) {
	writeToConsole(message, colour, GetStdHandle(STD_OUTPUT_HANDLE));
}

void platform_consoleWriteError(const char *message, const LogLevel colour) {
	writeToConsole(message, colour, GetStdHandle(STD_ERROR_HANDLE));
}


// Memory
#include <stdint.h>


bool readFromMemory(void *handle, const uintptr_t address, const size_t length, uint8_t *bytes) {
	if (!ReadProcessMemory(handle, (LPCVOID)address, bytes, length, NULL)) {
		memset(bytes, 0, length);
		platform_consoleWriteError("Failed to read memory\n", LogLevelError);
		return false;
	}
	return true;
}

uint8_t readByte(void *handle, const uintptr_t address) {
	uint8_t byte = 0;
	if (!ReadProcessMemory(handle, (LPCVOID)address, &byte, 1, NULL)) {
		platform_consoleWriteError("Failed to read byte\n", LogLevelError);
	}
	return byte;
}

void writeToMemory(void *handle, const uintptr_t address, const size_t length, const uint8_t *bytes) {
	if (!WriteProcessMemory(handle, (LPVOID)address, bytes, length, NULL)) {
		platform_consoleWriteError("Failed to write to memory\n", LogLevelError);
	}
}


// Process
#include <stdlib.h>
#include <tlhelp32.h>

#include "core/logger.h"


void platform_openProcess(ProcessContext *context) {
	context->handle = NULL;
	context->pid = 0;

	HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (hSnapshot == INVALID_HANDLE_VALUE) {
		LOG_ERROR("Failed to create process snapshot: %ld", GetLastError());
		return;
	}

	PROCESSENTRY32W pe;
	pe.dwSize = sizeof(PROCESSENTRY32W);


	DWORD pid = 0;
	{
		BOOL hResult = Process32FirstW(hSnapshot, &pe);
		while (hResult) {
			if (_wcsicmp(pe.szExeFile, L"fm.exe") == 0) {
				pid = pe.th32ProcessID;
				break;
			}
			hResult = Process32NextW(hSnapshot, &pe);
		}
	}

	CloseHandle(hSnapshot);

	if (pid == 0) {
		LOG_WARN("Process '%s' not found", "fm.exe");
		return;
	}

	HANDLE h = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION, FALSE, pid);
	if (h == NULL || h == INVALID_HANDLE_VALUE) {
		LOG_ERROR("Failed to open process with PID %ld: access denied or process not found", pid);
		return;
	}

	// Get the base address of the module
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
	if (snap == INVALID_HANDLE_VALUE) {
		LOG_ERROR("Failed to create module snapshot: %ld", GetLastError());
		CloseHandle(h);
		return;
	}

	MODULEENTRY32W me;
	uintptr_t baseAddr = 0;
	bool moduleNotFound = true;
	me.dwSize = sizeof(MODULEENTRY32W);
	if (Module32FirstW(snap, &me)) {
		do {
			if (_wcsicmp(me.szModule, L"fm.exe") == 0) {
				baseAddr = (uintptr_t)me.modBaseAddr;
				moduleNotFound = false;
				break;
			}
		} while (Module32NextW(snap, &me));
	}

	CloseHandle(snap);

	if (moduleNotFound) {
		LOG_ERROR("Module 'fm.exe' not found in process with PID %ld", pid);
		CloseHandle(h);
		return;
	}

	context->handle = h;
	context->pid = pid;
	context->moduleBaseAddress = baseAddr;
}

void platform_closeProcess(ProcessContext *context) {
	if (context->handle != NULL) {
		CloseHandle(context->handle);
	}
	*context = (ProcessContext){0};
}

// Threads
#define WM_RUN_CALLBACK (WM_APP + 1)

// Messages posted to a window, unlike a thread's, still arrive while Windows runs a loop of its own,
// as it does for as long as a window is being dragged
static HWND mainThreadWindow;

static LRESULT CALLBACK handleMainThreadMessage(
	HWND window,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam) {
	if (message == WM_RUN_CALLBACK) {
		((MainThreadCallback)wParam)((void *)lParam);
		return 0;
	}
	return DefWindowProcW(window, message, wParam, lParam);
}

bool platform_initMainThread(void) {
	const WNDCLASSW windowClass = {
		.lpfnWndProc = handleMainThreadMessage,
		.hInstance = GetModuleHandleW(NULL),
		.lpszClassName = L"YastMainThread",
	};
	RegisterClassW(&windowClass);
	mainThreadWindow = CreateWindowExW(
		0,
		windowClass.lpszClassName,
		NULL,
		0,
		0,
		0,
		0,
		0,
		HWND_MESSAGE,
		NULL,
		windowClass.hInstance,
		NULL);
	if (mainThreadWindow == NULL) {
		LOG_ERROR("Could not create the main thread's message window (%lu)", GetLastError());
		return false;
	}
	return true;
}

void platform_runOnMainThread(const MainThreadCallback callback, void *data) {
	if (!PostMessageW(mainThreadWindow, WM_RUN_CALLBACK, (WPARAM)callback, (LPARAM)data)) {
		LOG_ERROR("Could not queue a call on the main thread (%lu)", GetLastError());
	}
}

// Time
int64_t platform_getMicroseconds(void) {
	LARGE_INTEGER freq, count;
	QueryPerformanceFrequency(&freq);
	QueryPerformanceCounter(&count);
	return count.QuadPart * 1000000 / freq.QuadPart;
}

// Files
uint64_t platform_getModifiedTime(const wchar_t *path) {
	WIN32_FILE_ATTRIBUTE_DATA data;
	if (!GetFileAttributesExW(path, GetFileExInfoStandard, &data)) {
		return 0;
	}
	return (uint64_t)data.ftLastWriteTime.dwHighDateTime << 32 | data.ftLastWriteTime.dwLowDateTime;
}

bool platform_getDataPath(const wchar_t *fileName, wchar_t path[PLATFORM_PATH_LENGTH]) {
	path[0] = L'\0';
	wchar_t root[PLATFORM_PATH_LENGTH];
	const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", root, PLATFORM_PATH_LENGTH);
	if (length == 0 || length + wcslen(L"\\YaST\\") + wcslen(fileName) >= PLATFORM_PATH_LENGTH) {
		LOG_ERROR("Could not find %%LOCALAPPDATA%%");
		return false;
	}

	(void)swprintf(path, PLATFORM_PATH_LENGTH, L"%ls\\YaST", root);
	if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
		LOG_ERROR("Could not create %%LOCALAPPDATA%%\\YaST (%lu)", GetLastError());
		path[0] = L'\0';
		return false;
	}
	(void)swprintf(path, PLATFORM_PATH_LENGTH, L"%ls\\YaST\\%ls", root, fileName);
	return true;
}

bool platform_replaceFile(const wchar_t *from, const wchar_t *to) {
	return MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

bool platform_copyFromExecutableDirectory(const wchar_t *fileName, const wchar_t *path) {
	wchar_t source[PLATFORM_PATH_LENGTH];
	const DWORD length = GetModuleFileNameW(NULL, source, PLATFORM_PATH_LENGTH);
	if (length == 0 || length >= PLATFORM_PATH_LENGTH) {
		return false;
	}
	wchar_t *name = wcsrchr(source, L'\\') + 1; // the path is always a full one
	if ((size_t)(name - source) + wcslen(fileName) >= PLATFORM_PATH_LENGTH) {
		return false;
	}
	wcscpy(name, fileName);
	return CopyFileW(source, path, TRUE);
}
