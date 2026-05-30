#include "PipeClient.h"

#include <windows.h>

namespace facecp
{
    namespace
    {
        constexpr const wchar_t* kPipeName = L"\\\\.\\pipe\\FaceAuth";
        constexpr uint32_t kMaxFrameBytes = 64 * 1024;

        bool ReadExact(HANDLE pipe, uint8_t* buffer, DWORD length)
        {
            DWORD total = 0;
            while (total < length)
            {
                DWORD read = 0;
                if (!ReadFile(pipe, buffer + total, length - total, &read, nullptr) || read == 0)
                {
                    return false;
                }
                total += read;
            }
            return true;
        }
    }

    bool RequestVerdict(const Request& request, Response& response)
    {
        HANDLE pipe = INVALID_HANDLE_VALUE;
        for (int attempt = 0; attempt < 3; ++attempt)
        {
            pipe = CreateFileW(kPipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                               OPEN_EXISTING, 0, nullptr);
            if (pipe != INVALID_HANDLE_VALUE)
            {
                break;
            }
            if (GetLastError() != ERROR_PIPE_BUSY || !WaitNamedPipeW(kPipeName, 2000))
            {
                return false;
            }
        }
        if (pipe == INVALID_HANDLE_VALUE)
        {
            return false;
        }

        bool ok = false;
        const std::vector<uint8_t> requestFrame = EncodeRequest(request);

        DWORD written = 0;
        if (WriteFile(pipe, requestFrame.data(), static_cast<DWORD>(requestFrame.size()), &written, nullptr) &&
            written == requestFrame.size())
        {
            uint8_t prefix[sizeof(uint32_t)] = {};
            if (ReadExact(pipe, prefix, sizeof(prefix)))
            {
                const uint32_t length = static_cast<uint32_t>(prefix[0]) |
                                        (static_cast<uint32_t>(prefix[1]) << 8) |
                                        (static_cast<uint32_t>(prefix[2]) << 16) |
                                        (static_cast<uint32_t>(prefix[3]) << 24);
                if (length <= kMaxFrameBytes)
                {
                    std::vector<uint8_t> frame(sizeof(uint32_t) + length);
                    memcpy(frame.data(), prefix, sizeof(prefix));
                    if (ReadExact(pipe, frame.data() + sizeof(prefix), length))
                    {
                        if (auto decoded = DecodeResponse(frame))
                        {
                            response = *decoded;
                            ok = true;
                        }
                    }
                }
            }
        }

        CloseHandle(pipe);
        return ok;
    }
}
