// Stands in for gossamer's peripherals/tc.h, which needs the SAM L22's
// register definitions. accelerometer_status_face.c includes it but calls
// nothing from it; a face that does call tc_* fails to link, as it should.
#ifndef HARNESS_TC_H_
#define HARNESS_TC_H_
#endif // HARNESS_TC_H_
