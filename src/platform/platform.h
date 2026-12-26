// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/types.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// Logger
void platform_consoleWrite(const char *message, LogLevel colour);
void platform_consoleWriteError(const char *message, LogLevel colour);

// Memory
bool readFromMemory(void *handle, uintptr_t address, size_t length, uint8_t *bytes);
uint8_t readByte(void *handle, uintptr_t address);
void writeToMemory(void *handle, uintptr_t address, size_t length, const uint8_t *bytes);

// Process
void platform_openProcess(ProcessContext *context);
void platform_closeProcess(ProcessContext *context);

// Threads
typedef void (*MainThreadCallback)(void *data);

/** Call this on the main thread before anything uses platform_runOnMainThread(). */
bool platform_initMainThread(void);

/** Queues a call on the main thread, from any thread. Each thread's calls run in the order it made them. */
void platform_runOnMainThread(MainThreadCallback callback, void *data);

// Paths
void platform_getExecutableDirectory(char *buffer, size_t size);

/** @returns when the file was last written to, in no particular unit, or 0 if it can't be found */
uint64_t platform_getModifiedTime(const char *path);

// Time
int64_t platform_getMicroseconds(void);
