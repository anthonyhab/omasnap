/** @fileoverview Isolated allocation failure check for horizontal stitching.
 *  Keep the process-wide address space limit out of the threaded smoke suite. */
#include "stitch.hpp"

#include <QPainter>

#include <sys/resource.h>

#include <cstdio>

int main() {
  QImage frame(2048, 1024, QImage::Format_RGBA8888);
  frame.fill(Qt::white);
  bool ok = false;
  QString error;
  stitch::StitchAccumulator acc(frame, stitch::Axis::Horizontal, ok, error);
  QPainter(&frame).fillRect(1536, 0, 512, 1024, Qt::black);
  if (!ok || !acc.pushForward(frame, 512, error))
    return 1;

  // Deny new mappings only during finish(). The 10 MiB output needs a new
  // mapping, while the small diagnostic string fits in the existing heap.
  struct rlimit original {};
  if (getrlimit(RLIMIT_AS, &original) != 0)
    return 2;
  auto limited = original;
  limited.rlim_cur = 1;
  if (setrlimit(RLIMIT_AS, &limited) != 0)
    return 3;
  const QImage failed = acc.finish(error);
  if (setrlimit(RLIMIT_AS, &original) != 0)
    return 4;
  if (!failed.isNull() || error.isEmpty()) {
    std::fprintf(stderr, "Expected a reported stitch allocation failure\n");
    return 5;
  }

  error.clear();
  const QImage retry = acc.finish(error);
  if (retry.size() != QSize(2560, 1024) ||
      retry.pixel(2047, 0) != qRgb(255, 255, 255) ||
      retry.pixel(2048, 0) != qRgb(0, 0, 0)) {
    std::fprintf(stderr, "Could not recover the stitch after allocation failure\n");
    return 6;
  }
  return 0;
}
