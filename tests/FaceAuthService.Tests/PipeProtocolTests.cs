using System.Buffers.Binary;
using System.Text;
using FaceAuthService.Ipc;

namespace FaceAuthService.Tests;

// Round-trip and rejection tests for the C# Pipe Protocol codec. Together with
// the C++ codec tests these lock the cross-language wire contract: a request or
// response encodes and decodes back to an equal value, and any malformed frame
// is rejected rather than silently accepted.
public class PipeProtocolTests
{
    [Fact]
    public void Request_round_trips_logon_scenario()
    {
        var request = new Request(Scenario.Logon);

        var decoded = PipeProtocol.DecodeRequest(PipeProtocol.EncodeRequest(request));

        Assert.NotNull(decoded);
        Assert.Equal(Scenario.Logon, decoded!.Scenario);
    }

    [Fact]
    public void Request_round_trips_unlock_target_user()
    {
        var request = new Request(Scenario.Unlock, "CORP\\alice");

        var decoded = PipeProtocol.DecodeRequest(PipeProtocol.EncodeRequest(request));

        Assert.Equal(request, decoded);
    }

    [Fact]
    public void Response_round_trips_success_credential()
    {
        var response = new Response(Ok: true, Username: "alice", Password: "s3cret");

        var decoded = PipeProtocol.DecodeResponse(PipeProtocol.EncodeResponse(response));

        Assert.Equal(response, decoded);
    }

    [Fact]
    public void Response_round_trips_failure_reason()
    {
        var response = new Response(Ok: false, Reason: "No match");

        var decoded = PipeProtocol.DecodeResponse(PipeProtocol.EncodeResponse(response));

        Assert.Equal(response, decoded);
    }

    [Fact]
    public void Round_trips_non_ascii_strings()
    {
        // Vietnamese diacritics must survive the UTF-8 wire (this is a Vietnam-CID project).
        var response = new Response(Ok: true, Username: "Đặng Thị", Password: "mật-khẩu");

        var decoded = PipeProtocol.DecodeResponse(PipeProtocol.EncodeResponse(response));

        Assert.Equal(response, decoded);
    }

    [Fact]
    public void Encodes_with_little_endian_length_prefix_and_compact_utf8_json()
    {
        var frame = PipeProtocol.EncodeRequest(new Request(Scenario.Logon));

        var length = BinaryPrimitives.ReadUInt32LittleEndian(frame);
        Assert.Equal((uint)(frame.Length - 4), length);
        Assert.Equal("{\"scenario\":\"logon\"}", Encoding.UTF8.GetString(frame, 4, (int)length));
    }

    [Fact]
    public void Decode_rejects_buffer_shorter_than_length_prefix()
    {
        var tooShort = new byte[] { 0x01, 0x02 };

        Assert.Null(PipeProtocol.DecodeRequest(tooShort));
        Assert.Null(PipeProtocol.DecodeResponse(tooShort));
    }

    [Fact]
    public void Decode_rejects_truncated_payload()
    {
        // Prefix claims 20 bytes; only 2 are present.
        var truncated = new byte[] { 20, 0, 0, 0, (byte)'a', (byte)'b' };

        Assert.Null(PipeProtocol.DecodeRequest(truncated));
        Assert.Null(PipeProtocol.DecodeResponse(truncated));
    }

    [Fact]
    public void Decode_rejects_invalid_json()
    {
        var frame = FrameJson("this is not json");

        Assert.Null(PipeProtocol.DecodeRequest(frame));
        Assert.Null(PipeProtocol.DecodeResponse(frame));
    }

    [Fact]
    public void DecodeRequest_rejects_unknown_scenario()
    {
        var frame = FrameJson("""{"scenario":"banana"}""");

        Assert.Null(PipeProtocol.DecodeRequest(frame));
    }

    private static byte[] FrameJson(string json)
    {
        var payload = Encoding.UTF8.GetBytes(json);
        var frame = new byte[4 + payload.Length];
        BinaryPrimitives.WriteUInt32LittleEndian(frame, (uint)payload.Length);
        payload.CopyTo(frame, 4);
        return frame;
    }
}
