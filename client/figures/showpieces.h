#ifndef NANOMMO_CLIENT_FIGURES_SHOWPIECES_H_
#define NANOMMO_CLIENT_FIGURES_SHOWPIECES_H_

#include "client/figures/arts.h"

namespace nanommo {

/// The larger ones, each a picture of its own.
void DrawFracture(const Moment& m, Canvas& canvas);
void DrawSnowflake(const Moment& m, Canvas& canvas);
void DrawFirebird(const Moment& m, Canvas& canvas);
void DrawLightning(const Moment& m, Canvas& canvas);
void DrawRoots(const Moment& m, Canvas& canvas);
void DrawRift(const Moment& m, Canvas& canvas);
void DrawMoon(const Moment& m, Canvas& canvas);
void DrawLetter(const Moment& m, Canvas& canvas);
void DrawVoid(const Moment& m, Canvas& canvas);
void DrawPacket(const Moment& m, Canvas& canvas);
void DrawBloom(const Moment& m, Canvas& canvas);
void DrawPolygon(const Moment& m, Canvas& canvas);
void DrawRose(const Moment& m, Canvas& canvas);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SHOWPIECES_H_
