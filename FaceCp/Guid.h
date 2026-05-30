#pragma once

// CLSID of the FaceCp credential provider COM server.
// {2FEB2E60-102A-422D-8C47-484435E6D9A4}
//
// Guid.cpp includes <initguid.h> before this header to allocate the GUID;
// every other translation unit gets it as an extern reference.
DEFINE_GUID(CLSID_FaceCp,
            0x2feb2e60, 0x102a, 0x422d, 0x8c, 0x47, 0x48, 0x44, 0x35, 0xe6, 0xd9, 0xa4);
