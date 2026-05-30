using FaceAuthService.Credentials;
using FaceAuthService.Matching;
using FaceAuthService.Service;

var builder = Host.CreateApplicationBuilder(args);

// Run as a LocalSystem Windows Service (auto-start), but also runnable as a
// console app for the logged-in smoke test.
builder.Services.AddWindowsService(options => options.ServiceName = "FaceAuthService");

// The credential the service replays on a match, from appsettings "FaceAuth".
builder.Services.AddSingleton(_ =>
    builder.Configuration.GetSection("FaceAuth").Get<FaceAuthOptions>() ?? new FaceAuthOptions());

builder.Services.AddSingleton<CredentialProvisioner>();
builder.Services.AddSingleton<IVerdict, RandomVerdict>();         // POC: random pass/fail
builder.Services.AddSingleton<ICameraCapture, CameraCapture>();   // OpenCvSharp
builder.Services.AddSingleton<RequestHandler>();
builder.Services.AddHostedService<FaceAuthPipeServer>();

var host = builder.Build();
host.Run();
