using FaceAuthService.Matching;
using OpenCvSharp;

namespace FaceAuthService.Service;

/// <summary>
/// Takes a real Live Capture from webcam device 0 and writes it to
/// C:\ProgramData\FaceAuth\last_capture.jpg so a human can confirm the camera
/// fired (observability is a feature here). Integration-only: binds a real
/// device, so it is verified by eyeballing the saved frame, not by unit tests.
///
/// On any failure it logs and returns an empty frame -- the POC still proceeds to
/// the random verdict so the IPC/logon path stays observable even when capture at
/// the secure desktop is blocked (the feasibility question this POC answers).
/// </summary>
public sealed class CameraCapture : ICameraCapture
{
    private static readonly string CaptureDir = @"C:\ProgramData\FaceAuth";
    private static readonly string CapturePath = Path.Combine(CaptureDir, "last_capture.jpg");

    private readonly ILogger<CameraCapture> _logger;

    public CameraCapture(ILogger<CameraCapture> logger) => _logger = logger;

    public Frame Capture()
    {
        try
        {
            Directory.CreateDirectory(CaptureDir);

            using var camera = new VideoCapture(0);
            if (!camera.IsOpened())
            {
                _logger.LogWarning("Camera device 0 could not be opened.");
                return new Frame(Array.Empty<byte>());
            }

            using var mat = new Mat();
            for (var attempt = 0; attempt < 5; attempt++)
            {
                camera.Read(mat);
                if (!mat.Empty())
                {
                    break;
                }
            }

            if (mat.Empty())
            {
                _logger.LogWarning("Camera opened but returned an empty frame.");
                return new Frame(Array.Empty<byte>());
            }

            Cv2.ImEncode(".jpg", mat, out var jpeg);
            File.WriteAllBytes(CapturePath, jpeg);
            _logger.LogInformation("Live Capture saved to {Path} ({Bytes} bytes).", CapturePath, jpeg.Length);
            return new Frame(jpeg);
        }
        catch (Exception ex)
        {
            _logger.LogError(ex, "Camera capture failed.");
            return new Frame(Array.Empty<byte>());
        }
    }
}
