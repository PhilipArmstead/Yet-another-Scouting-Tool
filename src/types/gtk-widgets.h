// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Names for the GTK widgets our types point to, so that only the code using them needs GTK's
// headers. Each goes once its window is native.
typedef struct _GtkApplication GtkApplication;
typedef struct _GtkBuilder GtkBuilder;
typedef struct _GtkCheckButton GtkCheckButton;
typedef struct _GtkDropDown GtkDropDown;
typedef struct _GtkEntryBuffer GtkEntryBuffer;
typedef struct _GtkListBox GtkListBox;
typedef struct _GtkPopover GtkPopover;
typedef struct _GtkSearchEntry GtkSearchEntry;
typedef struct _GtkWidget GtkWidget;
