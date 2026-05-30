using System.Buffers.Binary;
using System.Text.Json;

namespace FaceAuthService.Ipc;

/// <summary>The logon surface a request is made from. Wire values: "logon" / "unlock".</summary>
public enum Scenario
{
    Logon,
    Unlock,
}

/// <summary>CP -> service. <see cref="TargetUser"/> is the account being unlocked; null = absent.</summary>
public sealed record Request(Scenario Scenario, string? TargetUser = null);

/// <summary>service -> CP. On a pass: Ok with Username + Password. On a fail: Ok=false with a Reason.</summary>
public sealed record Response(bool Ok, string? Username = null, string? Password = null, string? Reason = null);

/// <summary>
/// The C# mirror of the C++ FaceCp pipe codec. Wire format (canonical, see
/// docs/STRUCTURE.md): a 4-byte little-endian length prefix followed by that
/// many bytes of UTF-8 JSON. Decoders return null for any malformed frame so a
/// forged or truncated message can never be mistaken for a valid one.
/// </summary>
public static class PipeProtocol
{
    public static byte[] EncodeRequest(Request request)
    {
        using var json = new MemoryStream();
        using (var writer = new Utf8JsonWriter(json))
        {
            writer.WriteStartObject();
            writer.WriteString("scenario", ScenarioToWire(request.Scenario));
            if (!string.IsNullOrEmpty(request.TargetUser))
            {
                writer.WriteString("targetUser", request.TargetUser);
            }
            writer.WriteEndObject();
        }
        return Frame(json.ToArray());
    }

    public static Request? DecodeRequest(byte[] frame)
    {
        if (!TryUnframe(frame, out var payload))
        {
            return null;
        }

        try
        {
            using var document = JsonDocument.Parse(payload);
            var root = document.RootElement;
            if (root.ValueKind != JsonValueKind.Object ||
                !root.TryGetProperty("scenario", out var scenarioElement) ||
                scenarioElement.ValueKind != JsonValueKind.String)
            {
                return null;
            }

            var scenario = ScenarioFromWire(scenarioElement.GetString()!);
            if (scenario is null)
            {
                return null;
            }

            var targetUser = root.TryGetProperty("targetUser", out var targetUserElement) &&
                             targetUserElement.ValueKind == JsonValueKind.String
                ? targetUserElement.GetString()
                : null;

            return new Request(scenario.Value, targetUser);
        }
        catch (JsonException)
        {
            return null;
        }
    }

    public static byte[] EncodeResponse(Response response)
    {
        using var json = new MemoryStream();
        using (var writer = new Utf8JsonWriter(json))
        {
            writer.WriteStartObject();
            writer.WriteBoolean("ok", response.Ok);
            if (response.Ok)
            {
                writer.WriteString("username", response.Username ?? string.Empty);
                writer.WriteString("password", response.Password ?? string.Empty);
            }
            else
            {
                writer.WriteString("reason", response.Reason ?? string.Empty);
            }
            writer.WriteEndObject();
        }
        return Frame(json.ToArray());
    }

    public static Response? DecodeResponse(byte[] frame)
    {
        if (!TryUnframe(frame, out var payload))
        {
            return null;
        }

        try
        {
            using var document = JsonDocument.Parse(payload);
            var root = document.RootElement;
            if (root.ValueKind != JsonValueKind.Object ||
                !root.TryGetProperty("ok", out var okElement) ||
                (okElement.ValueKind != JsonValueKind.True && okElement.ValueKind != JsonValueKind.False))
            {
                return null;
            }

            return new Response(
                okElement.GetBoolean(),
                ReadOptionalString(root, "username"),
                ReadOptionalString(root, "password"),
                ReadOptionalString(root, "reason"));
        }
        catch (JsonException)
        {
            return null;
        }
    }

    private static string? ReadOptionalString(JsonElement root, string name) =>
        root.TryGetProperty(name, out var element) && element.ValueKind == JsonValueKind.String
            ? element.GetString()
            : null;

    private static byte[] Frame(byte[] jsonUtf8)
    {
        var frame = new byte[sizeof(uint) + jsonUtf8.Length];
        BinaryPrimitives.WriteUInt32LittleEndian(frame, (uint)jsonUtf8.Length);
        jsonUtf8.CopyTo(frame, sizeof(uint));
        return frame;
    }

    private static bool TryUnframe(byte[] frame, out ReadOnlyMemory<byte> payload)
    {
        payload = default;
        if (frame.Length < sizeof(uint))
        {
            return false;
        }
        uint length = BinaryPrimitives.ReadUInt32LittleEndian(frame);
        if (frame.Length < (long)sizeof(uint) + length)
        {
            return false;
        }
        payload = new ReadOnlyMemory<byte>(frame, sizeof(uint), (int)length);
        return true;
    }

    private static string ScenarioToWire(Scenario scenario) =>
        scenario == Scenario.Unlock ? "unlock" : "logon";

    private static Scenario? ScenarioFromWire(string wire) => wire switch
    {
        "logon" => Scenario.Logon,
        "unlock" => Scenario.Unlock,
        _ => null,
    };
}
