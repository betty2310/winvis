#pragma once

#include <credentialprovider.h>

// The fields that make up the single "Login with Face" tile. The tile carries
// no username/password edit boxes -- the credential comes from the service (or,
// in this no-IPC step, from a local config). The user just presses the command
// link; a small status line reports "Checking..." or an error.
enum FACE_FIELD_ID
{
    FFI_LABEL        = 0, // large text identifying the tile
    FFI_COMMAND_LINK = 1, // the "Login with Face" button
    FFI_STATUS       = 2, // small text: "", "Checking...", or an error reason
    FFI_NUM_FIELDS   = 3, // keep last: count of fields
};

// Pairs a field's visibility (which tile states show it) with its interactive
// state (focus, etc.).
struct FIELD_STATE_PAIR
{
    CREDENTIAL_PROVIDER_FIELD_STATE cpfs;
    CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE cpfis;
};

static const FIELD_STATE_PAIR s_rgFieldStatePairs[] =
{
    { CPFS_DISPLAY_IN_BOTH,          CPFIS_NONE }, // FFI_LABEL
    { CPFS_DISPLAY_IN_SELECTED_TILE, CPFIS_NONE }, // FFI_COMMAND_LINK
    { CPFS_DISPLAY_IN_SELECTED_TILE, CPFIS_NONE }, // FFI_STATUS
};

// Field index, type, and label. The labels are field names, not displayed
// values (the displayed value comes from GetStringValue).
static const CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR s_rgCredProvFieldDescriptors[] =
{
    { FFI_LABEL,        CPFT_LARGE_TEXT,   const_cast<LPWSTR>(L"Face Login") },
    { FFI_COMMAND_LINK, CPFT_COMMAND_LINK, const_cast<LPWSTR>(L"Login with Face") },
    { FFI_STATUS,       CPFT_SMALL_TEXT,   const_cast<LPWSTR>(L"Status") },
};
