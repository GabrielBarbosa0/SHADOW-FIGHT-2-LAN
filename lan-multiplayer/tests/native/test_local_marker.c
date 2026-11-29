#include <assert.h>
#include "../../lan_bridge/android/native/sf2_local_marker.h"
int main(void) {
    assert(lan_local_marker_x(true, 1, true, -200, 1000, 700, 1, 0) == -200);
    assert(lan_local_marker_x(true, 2, true, -200, 1000, 700, 1, 0) == 200);
    assert(lan_local_marker_x(true, 2, true, -200, 1000, 700, 2, -50) == 350);
    // Crossing sides: ownership follows P2, not the right half of the screen.
    assert(lan_local_marker_x(true, 2, true, 200, 1000, 300, 1, 0) == -200);
    assert(lan_local_marker_x(false, 2, true, -200, 1000, 700, 1, 0) == -200);
    assert(lan_local_marker_x(true, 2, false, -200, 1000, 700, 1, 0) == -200);
    assert(lan_local_marker_x(true, 0, true, -200, 1000, 700, 1, 0) == -200);
    assert(lan_local_marker_x(true, 2, true, -200, 1000, NAN, 1, 0) == -200);
    assert(lan_local_marker_x(true, 2, true, -200, 1000, 700, 0, 0) == -200);
    return 0;
}
