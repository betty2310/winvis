using FaceAuthService.Credentials;
using FaceAuthService.Ipc;
using FaceAuthService.Matching;

namespace FaceAuthService.Service;

/// <summary>Takes a Live Capture from the camera and persists it to disk.</summary>
public interface ICameraCapture
{
    Frame Capture();
}

/// <summary>
/// The orchestration core: capture -> verdict -> provision -> respond. Pure given
/// its collaborators, so it is unit-tested with fakes; the named-pipe transport
/// and the OpenCvSharp camera around it are the integration glue.
/// </summary>
public sealed class RequestHandler
{
    private readonly ICameraCapture _camera;
    private readonly IVerdict _verdict;
    private readonly CredentialProvisioner _provisioner;

    public RequestHandler(ICameraCapture camera, IVerdict verdict, CredentialProvisioner provisioner)
    {
        _camera = camera;
        _verdict = verdict;
        _provisioner = provisioner;
    }

    public Response Handle(Request request)
    {
        var frame = _camera.Capture();

        if (!_verdict.Evaluate(frame).IsMatch)
        {
            return new Response(false, Reason: "Face not recognized.");
        }

        var credential = _provisioner.Provision();
        if (credential is null)
        {
            return new Response(false, Reason: "No credential configured.");
        }

        return new Response(true, credential.Username, credential.Password);
    }
}
