#include "PipeProtocol.h"

#include <windows.h>
#include <nlohmann/json.hpp>

namespace facecp
{
    namespace
    {
        using nlohmann::json;

        std::string Utf8FromWide(const std::wstring& wide)
        {
            if (wide.empty())
            {
                return {};
            }
            const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(),
                                                  static_cast<int>(wide.size()),
                                                  nullptr, 0, nullptr, nullptr);
            std::string utf8(static_cast<size_t>(bytes), '\0');
            WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                                utf8.data(), bytes, nullptr, nullptr);
            return utf8;
        }

        std::wstring WideFromUtf8(const std::string& utf8)
        {
            if (utf8.empty())
            {
                return {};
            }
            const int chars = MultiByteToWideChar(CP_UTF8, 0, utf8.data(),
                                                  static_cast<int>(utf8.size()), nullptr, 0);
            std::wstring wide(static_cast<size_t>(chars), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                                wide.data(), chars);
            return wide;
        }

        // 4-byte little-endian length prefix + UTF-8 JSON payload.
        std::vector<uint8_t> Frame(const std::string& jsonText)
        {
            const auto length = static_cast<uint32_t>(jsonText.size());
            std::vector<uint8_t> frame;
            frame.reserve(sizeof(uint32_t) + jsonText.size());
            frame.push_back(static_cast<uint8_t>(length & 0xFF));
            frame.push_back(static_cast<uint8_t>((length >> 8) & 0xFF));
            frame.push_back(static_cast<uint8_t>((length >> 16) & 0xFF));
            frame.push_back(static_cast<uint8_t>((length >> 24) & 0xFF));
            frame.insert(frame.end(), jsonText.begin(), jsonText.end());
            return frame;
        }

        // Extracts the JSON payload, or nullopt if the frame is too short or its
        // length prefix overruns the buffer.
        std::optional<std::string> Unframe(const std::vector<uint8_t>& frame)
        {
            if (frame.size() < sizeof(uint32_t))
            {
                return std::nullopt;
            }
            const auto length = static_cast<uint32_t>(frame[0]) |
                                (static_cast<uint32_t>(frame[1]) << 8) |
                                (static_cast<uint32_t>(frame[2]) << 16) |
                                (static_cast<uint32_t>(frame[3]) << 24);
            if (frame.size() < sizeof(uint32_t) + static_cast<size_t>(length))
            {
                return std::nullopt;
            }
            return std::string(frame.begin() + sizeof(uint32_t),
                               frame.begin() + sizeof(uint32_t) + length);
        }

        const char* ScenarioToWire(Scenario scenario)
        {
            return scenario == Scenario::Unlock ? "unlock" : "logon";
        }

        std::optional<Scenario> ScenarioFromWire(const std::string& wire)
        {
            if (wire == "logon")
            {
                return Scenario::Logon;
            }
            if (wire == "unlock")
            {
                return Scenario::Unlock;
            }
            return std::nullopt;
        }
    }

    std::vector<uint8_t> EncodeRequest(const Request& request)
    {
        json message;
        message["scenario"] = ScenarioToWire(request.scenario);
        if (!request.targetUser.empty())
        {
            message["targetUser"] = Utf8FromWide(request.targetUser);
        }
        return Frame(message.dump());
    }

    std::optional<Request> DecodeRequest(const std::vector<uint8_t>& frame)
    {
        const auto payload = Unframe(frame);
        if (!payload)
        {
            return std::nullopt;
        }

        const json message = json::parse(*payload, nullptr, /*allow_exceptions*/ false);
        if (message.is_discarded() || !message.is_object() ||
            !message.contains("scenario") || !message["scenario"].is_string())
        {
            return std::nullopt;
        }

        const auto scenario = ScenarioFromWire(message["scenario"].get<std::string>());
        if (!scenario)
        {
            return std::nullopt;
        }

        Request request;
        request.scenario = *scenario;
        if (message.contains("targetUser") && message["targetUser"].is_string())
        {
            request.targetUser = WideFromUtf8(message["targetUser"].get<std::string>());
        }
        return request;
    }

    std::vector<uint8_t> EncodeResponse(const Response& response)
    {
        json message;
        message["ok"] = response.ok;
        if (response.ok)
        {
            message["username"] = Utf8FromWide(response.username);
            message["password"] = Utf8FromWide(response.password);
        }
        else
        {
            message["reason"] = Utf8FromWide(response.reason);
        }
        return Frame(message.dump());
    }

    std::optional<Response> DecodeResponse(const std::vector<uint8_t>& frame)
    {
        const auto payload = Unframe(frame);
        if (!payload)
        {
            return std::nullopt;
        }

        const json message = json::parse(*payload, nullptr, /*allow_exceptions*/ false);
        if (message.is_discarded() || !message.is_object() ||
            !message.contains("ok") || !message["ok"].is_boolean())
        {
            return std::nullopt;
        }

        Response response;
        response.ok = message["ok"].get<bool>();
        if (message.contains("username") && message["username"].is_string())
        {
            response.username = WideFromUtf8(message["username"].get<std::string>());
        }
        if (message.contains("password") && message["password"].is_string())
        {
            response.password = WideFromUtf8(message["password"].get<std::string>());
        }
        if (message.contains("reason") && message["reason"].is_string())
        {
            response.reason = WideFromUtf8(message["reason"].get<std::string>());
        }
        return response;
    }
}
