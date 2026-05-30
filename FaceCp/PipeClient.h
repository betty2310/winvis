#pragma once

#include "PipeProtocol.h"

namespace facecp
{
    // Connects to \\.\pipe\FaceAuth (the Face Auth Service), sends the request,
    // and fills response with the service's Match Verdict reply. Returns false on
    // any transport failure (service not running, pipe error, malformed reply) so
    // the caller can fall back or show an error -- it never fabricates a verdict.
    bool RequestVerdict(const Request& request, Response& response);
}
