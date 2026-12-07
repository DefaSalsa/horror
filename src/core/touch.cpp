#include "touch.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

bool ParseTouchLine(const std::string& v, TouchCtl& t) {
    TouchCtl c; char lab[40] = "";
    if (sscanf(v.c_str(), "%d|%f|%f|%f|%d|%39[^\r\n]", &c.kind, &c.x, &c.y, &c.size, &c.key, lab) < 5) return false;
    if (!std::isfinite(c.x) || !std::isfinite(c.y) || !std::isfinite(c.size)) return false;
    c.kind = std::clamp(c.kind, 0, 2); c.key = std::clamp(c.key, 0, 4);
    c.x = std::clamp(c.x, 0.f, 1.f); c.y = std::clamp(c.y, 0.f, 1.f); c.size = std::clamp(c.size, 0.02f, 0.4f);
    c.label = lab; t = c; return true;
}

std::string TouchLine(const TouchCtl& t) {
    char b[256]; snprintf(b, sizeof b, "touch=%d|%g|%g|%g|%d|%s", t.kind, t.x, t.y, t.size, t.key, t.label.c_str());
    return b;
}

std::vector<TouchCtl> DefaultTouchPreset() {
    TouchCtl joy; joy.kind = 2; joy.x = 0.15f; joy.y = 0.75f; joy.size = 0.1f; joy.key = 0; joy.label = "";
    TouchCtl a; a.kind = 0; a.x = 0.87f; a.y = 0.78f; a.size = 0.08f; a.key = 0; a.label = "A";
    return {joy, a};
}

void EvalTouch(const std::vector<TouchCtl>& ctls, float w, float h, const std::vector<TouchPoint>& pts, bool down[5], std::vector<TouchState>* states) {
    for (int k = 0; k < 5; k++) down[k] = false;
    if (states) states->assign(ctls.size(), TouchState());
    float mn = w < h ? w : h;
    for (size_t i = 0; i < ctls.size(); i++) {
        const TouchCtl& t = ctls[i];
        TouchState st; st.cx = t.x * w; st.cy = t.y * h; st.r = std::max(8.f, t.size * mn);
        float act = t.kind == 0 ? st.r : (t.kind == 2 ? st.r * 2.f : st.r * 1.2f);
        st.hx = st.cx; st.hy = st.cy;
        for (const TouchPoint& p : pts) {
            float dx = p.x - st.cx, dy = p.y - st.cy;
            if (dx * dx + dy * dy <= act * act) { st.active = true; st.hx = p.x; st.hy = p.y; }
        }
        if (st.active) {
            if (t.kind == 0) down[std::clamp(t.key, 0, 4)] = true;
            else {
                float dx = (st.hx - st.cx) / st.r, dy = (st.hy - st.cy) / st.r;
                if (dx < -0.35f) { down[1] = true; st.dir[0] = true; }
                if (dx > 0.35f) { down[2] = true; st.dir[1] = true; }
                if (dy < -0.35f) { down[3] = true; st.dir[2] = true; }
                if (dy > 0.35f) { down[4] = true; st.dir[3] = true; }
            }
        }
        if (states) (*states)[i] = st;
    }
}
