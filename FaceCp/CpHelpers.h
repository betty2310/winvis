#pragma once

#include <windows.h>
#include <credentialprovider.h>

// Looks up the Negotiate authentication package id LogonUI must stamp into the
// credential serialization. (Adapted from the Microsoft samplecredentialprovider
// helpers -- security-sensitive LSA plumbing kept verbatim in behavior.)
HRESULT RetrieveNegotiateAuthPackage(ULONG* pulAuthPackage);

// Deep-copies a field descriptor into a CoTaskMemAlloc'd block (LogonUI frees it).
HRESULT FieldDescriptorCoAllocCopy(const CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR& rcpfd,
                                   CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR** ppcpfd);

// Deep-copies a field descriptor into caller-owned storage (pszLabel via CoTaskMemAlloc).
HRESULT FieldDescriptorCopy(const CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR& rcpfd,
                            CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR* pcpfd);
