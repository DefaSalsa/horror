use macroquad::prelude::*;
use std::collections::HashMap;
use std::net::{SocketAddr, UdpSocket};

const PORT: u16 = 7777;
const MAP: [&str; 15] = [
    "########################",
    "#S.....#.......#.......#",
    "#......#.......#...N...#",
    "#..N...................#",
    "#......#.......#.......#",
    "####.###########.#######",
    "#......................#",
    "#..##..###..###..##....#",
    "#..##.....N............#",
    "#......###..###..##..N.#",
    "#......................#",
    "####.####.####.####.####",
    "#.......#.......#......#",
    "#.......#...E...#......#",
    "########################",
];
const STORY: [&str; 4] = [
    "Catatan 1: Tahun 2009, 12 siswa Geng Sekolah hilang saat malam ujian.",
    "Catatan 2: Pak Darto, guru piket, mengunci semua gerbang dari dalam.",
    "Catatan 3: Ia mengira siswa mencuri soal. Mereka bersembunyi di ruang bawah.",
    "Catatan 4: Gerbang hijau hanya terbuka bagi yang tahu kebenaran. LARI!",
];

struct Peer { id: u32, x: f32, z: f32, seen: f64 }

fn cell(x: i32, z: i32) -> u8 {
    if x < 0 || z < 0 { return b'#'; }
    MAP.get(z as usize).and_then(|r| r.as_bytes().get(x as usize)).copied().unwrap_or(b'#')
}
fn blocked(x: f32, z: f32) -> bool {
    let r = 0.25;
    [(-r, -r), (r, -r), (-r, r), (r, r)]
        .iter()
        .any(|(a, b)| cell((x + a).floor() as i32, (z + b).floor() as i32) == b'#')
}
fn try_move(x: &mut f32, z: &mut f32, dx: f32, dz: f32) {
    if !blocked(*x + dx, *z) { *x += dx; }
    if !blocked(*x, *z + dz) { *z += dz; }
}
fn find(c: u8) -> Vec<(f32, f32)> {
    let mut v = vec![];
    for (z, r) in MAP.iter().enumerate() {
        for (x, ch) in r.bytes().enumerate() {
            if ch == c { v.push((x as f32 + 0.5, z as f32 + 0.5)); }
        }
    }
    v
}
fn conf() -> Conf {
    Conf { window_title: "Horror School Gang".into(), ..Default::default() }
}
fn dist(a: f32, b: f32, c: f32, d: f32) -> f32 { ((a - c).powi(2) + (b - d).powi(2)).sqrt() }

#[macroquad::main(conf)]
async fn main() {
    let notes = find(b'N');
    let spawn = find(b'S')[0];
    let exit = find(b'E')[0];
    let (mut px, mut pz) = spawn;
    let mut yaw = 0.0f32;
    let mut sock: Option<UdpSocket> = None;
    let mut host = false;
    let mut my_id: Option<u32> = None;
    let mut server: Option<SocketAddr> = None;
    let mut peers: HashMap<SocketAddr, Peer> = HashMap::new();
    let mut others: Vec<(u32, f32, f32)> = vec![];
    let (mut gx, mut gz) = (20.5f32, 10.5f32);
    let mut mask = 0u32;
    let mut win = false;
    let mut msg = String::new();
    let mut msg_t = -100.0f64;
    let mut flash = 0.0f32;
    let mut stick: Option<(u64, Vec2)> = None;
    let mut mv = Vec2::ZERO;
    let mut looks: HashMap<u64, Vec2> = HashMap::new();
    let mut tick = 0.0f64;
    let mut next_id = 1u32;

    loop {
        let dt = get_frame_time();
        let now = get_time();
        let (w, h) = (screen_width(), screen_height());
        clear_background(BLACK);

        // ---------- MENU ----------
        if sock.is_none() {
            draw_text("HORROR SCHOOL GANG", w * 0.08, h * 0.25, h * 0.13, RED);
            draw_text("Multiplayer WiFi/Hotspot lokal - tanpa batas pemain", w * 0.08, h * 0.35, h * 0.05, GRAY);
            let b1 = Rect::new(w * 0.15, h * 0.5, w * 0.3, h * 0.2);
            let b2 = Rect::new(w * 0.55, h * 0.5, w * 0.3, h * 0.2);
            for (b, t) in [(b1, "HOST"), (b2, "JOIN")] {
                draw_rectangle(b.x, b.y, b.w, b.h, DARKGRAY);
                draw_text(t, b.x + b.w * 0.25, b.y + b.h * 0.65, h * 0.1, WHITE);
            }
            if is_mouse_button_pressed(MouseButton::Left) {
                let (mx, my) = mouse_position();
                let p = vec2(mx, my);
                if b1.contains(p) {
                    if let Ok(s) = UdpSocket::bind(("0.0.0.0", PORT)) {
                        s.set_nonblocking(true).ok();
                        sock = Some(s);
                        host = true;
                        my_id = Some(0);
                    }
                } else if b2.contains(p) {
                    if let Ok(s) = UdpSocket::bind(("0.0.0.0", 0)) {
                        s.set_nonblocking(true).ok();
                        s.set_broadcast(true).ok();
                        sock = Some(s);
                    }
                }
            }
            next_frame().await;
            continue;
        }
        let s = sock.as_ref().unwrap();

        // ---------- INPUT ----------
        if my_id.is_some() && !win {
            for t in touches() {
                match t.phase {
                    TouchPhase::Started => {
                        if t.position.x < w * 0.5 && stick.is_none() {
                            stick = Some((t.id, t.position));
                        } else {
                            looks.insert(t.id, t.position);
                        }
                    }
                    TouchPhase::Moved | TouchPhase::Stationary => {
                        if let Some((id, o)) = stick {
                            if id == t.id { mv = ((t.position - o) / 90.0).clamp_length_max(1.0); }
                        }
                        if let Some(l) = looks.get_mut(&t.id) {
                            yaw += (t.position.x - l.x) * 0.006;
                            *l = t.position;
                        }
                    }
                    _ => {
                        if stick.map(|s| s.0) == Some(t.id) { stick = None; mv = Vec2::ZERO; }
                        looks.remove(&t.id);
                    }
                }
            }
            let sp = 2.6 * dt;
            let (c, sn) = (yaw.cos(), yaw.sin());
            try_move(&mut px, &mut pz, (c * -mv.y - sn * mv.x) * sp, (sn * -mv.y + c * mv.x) * sp);
            for (i, (nx, nz)) in notes.iter().enumerate() {
                if mask & (1 << i) == 0 && dist(px, pz, *nx, *nz) < 0.8 {
                    mask |= 1 << i;
                    msg = STORY[i].to_string();
                    msg_t = now;
                }
            }
        }

        // ---------- NETWORK RECV ----------
        let mut buf = [0u8; 1024];
        while let Ok((n, addr)) = s.recv_from(&mut buf) {
            let t = String::from_utf8_lossy(&buf[..n]).to_string();
            let p: Vec<&str> = t.split('|').collect();
            match (host, p[0]) {
                (true, "J") => {
                    if !peers.contains_key(&addr) {
                        peers.insert(addr, Peer { id: next_id, x: spawn.0, z: spawn.1, seen: now });
                        next_id += 1;
                    }
                    let id = peers[&addr].id;
                    let _ = s.send_to(format!("I|{}", id).as_bytes(), addr);
                }
                (true, "P") if p.len() >= 4 => {
                    if let Some(pe) = peers.get_mut(&addr) {
                        pe.x = p[1].parse().unwrap_or(pe.x);
                        pe.z = p[2].parse().unwrap_or(pe.z);
                        pe.seen = now;
                        mask |= p[3].parse::<u32>().unwrap_or(0) & 15;
                    }
                }
                (false, "I") if p.len() >= 2 => {
                    if my_id.is_none() { my_id = p[1].parse().ok(); server = Some(addr); }
                }
                (false, "S") if p.len() >= 6 => {
                    gx = p[1].parse().unwrap_or(gx);
                    gz = p[2].parse().unwrap_or(gz);
                    mask |= p[3].parse::<u32>().unwrap_or(0) & 15;
                    win = p[4] == "1";
                    others.clear();
                    for e in p[5].split(';') {
                        let f: Vec<&str> = e.split(',').collect();
                        if f.len() == 3 {
                            if let (Ok(id), Ok(x), Ok(z)) = (f[0].parse::<u32>(), f[1].parse::<f32>(), f[2].parse::<f32>()) {
                                if Some(id) != my_id { others.push((id, x, z)); }
                            }
                        }
                    }
                }
                (false, "R") => { px = spawn.0; pz = spawn.1; flash = 1.0; }
                _ => {}
            }
        }

        // ---------- HOST: GHOST + WIN ----------
        if host && !win {
            let mut best = (f32::MAX, px, pz);
            let mut all = vec![(px, pz)];
            for p in peers.values() { all.push((p.x, p.z)); }
            for (x, z) in &all {
                let d = dist(*x, *z, gx, gz);
                if d < best.0 { best = (d, *x, *z); }
            }
            let d = best.0.max(0.01);
            gx += (best.1 - gx) / d * 1.7 * dt;
            gz += (best.2 - gz) / d * 1.7 * dt;
            let mut caught = false;
            if dist(px, pz, gx, gz) < 0.8 { px = spawn.0; pz = spawn.1; flash = 1.0; caught = true; }
            for (a, p) in peers.iter_mut() {
                if dist(p.x, p.z, gx, gz) < 0.8 {
                    p.x = spawn.0; p.z = spawn.1;
                    let _ = s.send_to(b"R", *a);
                    caught = true;
                }
            }
            if caught { gx = 20.5; gz = 10.5; }
            if mask == 15 && all.iter().any(|(x, z)| dist(*x, *z, exit.0, exit.1) < 1.0) { win = true; }
        }
        if mask == 15 && dist(px, pz, exit.0, exit.1) < 1.0 { win = true; }

        // ---------- NETWORK SEND ----------
        if now - tick > 0.05 {
            tick = now;
            if host {
                peers.retain(|_, p| now - p.seen < 5.0);
                others = peers.values().map(|p| (p.id, p.x, p.z)).collect();
                let mut list = format!("0,{:.2},{:.2}", px, pz);
                for p in peers.values() { list += &format!(";{},{:.2},{:.2}", p.id, p.x, p.z); }
                let m = format!("S|{:.2}|{:.2}|{}|{}|{}", gx, gz, mask, win as u8, list);
                for a in peers.keys() { let _ = s.send_to(m.as_bytes(), a); }
            } else if let Some(a) = server {
                let _ = s.send_to(format!("P|{:.2}|{:.2}|{}", px, pz, mask).as_bytes(), a);
            } else {
                let _ = s.send_to(b"J", ("255.255.255.255", PORT));
            }
        }

        // ---------- RENDER 3D ----------
        set_camera(&Camera3D {
            position: vec3(px, 0.9, pz),
            target: vec3(px + yaw.cos(), 0.9, pz + yaw.sin()),
            up: vec3(0.0, 1.0, 0.0),
            fovy: 1.1,
            ..Default::default()
        });
        draw_plane(vec3(12.0, 0.0, 7.5), vec2(12.0, 7.5), None, Color::new(0.06, 0.05, 0.05, 1.0));
        draw_plane(vec3(12.0, 2.5, 7.5), vec2(12.0, 7.5), None, Color::new(0.03, 0.03, 0.03, 1.0));
        let fl = 0.85 + 0.15 * (now * 13.0).sin() as f32;
        for dz in -9..=9 {
            for dx in -9..=9 {
                let (cx, cz) = (px as i32 + dx, pz as i32 + dz);
                if cell(cx, cz) != b'#' { continue; }
                let d = dist(px, pz, cx as f32 + 0.5, cz as f32 + 0.5);
                if d > 9.0 { continue; }
                let b = (1.0 - d / 9.0) * fl;
                draw_cube(vec3(cx as f32 + 0.5, 1.25, cz as f32 + 0.5), vec3(1.0, 2.5, 1.0), None, Color::new(0.5 * b, 0.45 * b, 0.4 * b, 1.0));
            }
        }
        for (i, (nx, nz)) in notes.iter().enumerate() {
            if mask & (1 << i) == 0 {
                draw_cube(vec3(*nx, 0.5 + 0.1 * (now * 3.0).sin() as f32, *nz), vec3(0.25, 0.35, 0.05), None, YELLOW);
            }
        }
        let gate = if mask == 15 { GREEN } else { DARKGREEN };
        draw_cube(vec3(exit.0, 1.0, exit.1), vec3(0.4, 2.0, 0.4), None, gate);
        for (_, x, z) in &others {
            draw_cube(vec3(*x, 0.8, *z), vec3(0.5, 1.6, 0.5), None, SKYBLUE);
        }
        draw_cube(vec3(gx, 1.0, gz), vec3(0.6, 2.0, 0.6), None, Color::new(0.35, 0.0, 0.0, 1.0));
        draw_sphere(vec3(gx, 2.2, gz), 0.3, None, WHITE);

        // ---------- HUD ----------
        set_default_camera();
        let gd = dist(px, pz, gx, gz);
        if gd < 3.0 { draw_rectangle(0.0, 0.0, w, h, Color::new(0.6, 0.0, 0.0, 0.35 * (1.0 - gd / 3.0))); }
        if flash > 0.0 { draw_rectangle(0.0, 0.0, w, h, Color::new(1.0, 0.0, 0.0, flash)); flash -= dt; }
        draw_text(&format!("Catatan: {}/4   Pemain: {}", mask.count_ones(), others.len() + 1), 12.0, h * 0.07, h * 0.05, WHITE);
        if my_id.is_none() { draw_text("Mencari host di jaringan lokal...", w * 0.2, h * 0.5, h * 0.07, ORANGE); }
        if now - msg_t < 7.0 { draw_text(&msg, 12.0, h * 0.92, h * 0.045, YELLOW); }
        if mask == 15 && !win { draw_text("Semua catatan terkumpul! Menuju gerbang hijau!", 12.0, h * 0.14, h * 0.05, GREEN); }
        if win {
            draw_rectangle(0.0, 0.0, w, h, Color::new(0.0, 0.0, 0.0, 0.8));
            draw_text("KALIAN KELUAR! TAMAT", w * 0.15, h * 0.5, h * 0.12, GREEN);
        }
        if let Some((_, o)) = stick {
            draw_circle_lines(o.x, o.y, 50.0, 3.0, WHITE);
            draw_circle(o.x + mv.x * 50.0, o.y + mv.y * 50.0, 20.0, Color::new(1.0, 1.0, 1.0, 0.5));
        }
        next_frame().await;
    }
}
