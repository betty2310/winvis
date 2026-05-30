using System.Buffers.Binary;
using System.IO.Pipes;
using System.Security.AccessControl;
using System.Security.Principal;
using FaceAuthService.Ipc;

namespace FaceAuthService.Service;

/// <summary>
/// Named-pipe transport (the glue around <see cref="RequestHandler"/>). Listens
/// on \\.\pipe\FaceAuth in the global namespace with an ACL restricted to SYSTEM
/// so a normal user process can't forge a Match Verdict. One request/response per
/// connection, length-prefixed JSON. Verified by the end-to-end demo, not units.
/// </summary>
public sealed class FaceAuthPipeServer : BackgroundService
{
    private const string PipeName = "FaceAuth";
    private const uint MaxFrameBytes = 64 * 1024;

    private readonly RequestHandler _handler;
    private readonly ILogger<FaceAuthPipeServer> _logger;

    public FaceAuthPipeServer(RequestHandler handler, ILogger<FaceAuthPipeServer> logger)
    {
        _handler = handler;
        _logger = logger;
    }

    protected override async Task ExecuteAsync(CancellationToken stoppingToken)
    {
        _logger.LogInformation(@"FaceAuth pipe server listening on \\.\pipe\{Pipe} (SYSTEM only).", PipeName);

        while (!stoppingToken.IsCancellationRequested)
        {
            try
            {
                using var server = CreateServer();
                await server.WaitForConnectionAsync(stoppingToken);
                await HandleConnectionAsync(server, stoppingToken);
            }
            catch (OperationCanceledException)
            {
                break;
            }
            catch (Exception ex)
            {
                _logger.LogError(ex, "Pipe server loop error.");
            }
        }
    }

    private static NamedPipeServerStream CreateServer()
    {
        var security = new PipeSecurity();
        var system = new SecurityIdentifier(WellKnownSidType.LocalSystemSid, null);
        security.AddAccessRule(new PipeAccessRule(system, PipeAccessRights.FullControl, AccessControlType.Allow));

        return NamedPipeServerStreamAcl.Create(
            PipeName,
            PipeDirection.InOut,
            maxNumberOfServerInstances: 1,
            PipeTransmissionMode.Byte,
            PipeOptions.Asynchronous,
            inBufferSize: 0,
            outBufferSize: 0,
            security);
    }

    private async Task HandleConnectionAsync(NamedPipeServerStream server, CancellationToken ct)
    {
        var frame = await ReadFrameAsync(server, ct);
        if (frame is null)
        {
            return;
        }

        var request = PipeProtocol.DecodeRequest(frame);
        if (request is null)
        {
            _logger.LogWarning("Rejected a malformed request frame.");
            return;
        }

        _logger.LogInformation("Request: scenario={Scenario}, targetUser={User}",
            request.Scenario, request.TargetUser ?? "(none)");

        var response = _handler.Handle(request);

        _logger.LogInformation("Response: ok={Ok}, reason={Reason}", response.Ok, response.Reason ?? string.Empty);

        var bytes = PipeProtocol.EncodeResponse(response);
        await server.WriteAsync(bytes, ct);
        await server.FlushAsync(ct);
    }

    private static async Task<byte[]?> ReadFrameAsync(Stream stream, CancellationToken ct)
    {
        var prefix = new byte[sizeof(uint)];
        if (!await ReadExactlyAsync(stream, prefix, ct))
        {
            return null;
        }

        var length = BinaryPrimitives.ReadUInt32LittleEndian(prefix);
        if (length > MaxFrameBytes)
        {
            return null;
        }

        var payload = new byte[length];
        if (!await ReadExactlyAsync(stream, payload, ct))
        {
            return null;
        }

        var frame = new byte[sizeof(uint) + length];
        prefix.CopyTo(frame, 0);
        payload.CopyTo(frame, sizeof(uint));
        return frame;
    }

    private static async Task<bool> ReadExactlyAsync(Stream stream, byte[] buffer, CancellationToken ct)
    {
        var offset = 0;
        while (offset < buffer.Length)
        {
            var read = await stream.ReadAsync(buffer.AsMemory(offset), ct);
            if (read == 0)
            {
                return false;
            }
            offset += read;
        }
        return true;
    }
}
