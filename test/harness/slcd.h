// Stands in for gossamer's peripherals/slcd.h, which needs the SAM L22's
// register definitions. fast_stopwatch_face.c includes it but calls nothing
// from it; a face that does call slcd_* fails to link, as it should.
#ifndef HARNESS_SLCD_H_
#define HARNESS_SLCD_H_
#endif // HARNESS_SLCD_H_
