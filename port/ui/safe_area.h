#ifndef KF_UI_SAFE_AREA_H
#define KF_UI_SAFE_AREA_H
// Keeps a phone's full-screen document clear of a camera's cutout, rounded corners and system bars:
// sizes its #safe-left, #safe-right, #safe-top and #safe-bottom. Each frame, as the phone may turn.
// Game thread.

namespace verdite::ui {
class Document;
}

namespace kf::ext {
void write_safe_area(verdite::ui::Document &page);
}

#endif // KF_UI_SAFE_AREA_H
