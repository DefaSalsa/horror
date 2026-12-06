extends RefCounted
## Naskah cerita & cutscene (Bahasa Indonesia).

static func intro() -> Array:
    var a := Vector3(0, 1.7, 3.5)
    return [
        {"black": true, "text": "SMA Nusa Bakti\n23.47", "who": "", "dur": 3.0, "hold": 1.2},
        {"cam": a, "look": Vector3(0, 1.5, -30), "drift": Vector3(0, 0, -1.5), "who": "Raka",
            "text": "Pesan terakhir Dina masih terbuka di layar: \"Aku di sekolah. Dia sudah menunggu kita.\"", "fx": "flicker"},
        {"cam": Vector3(-2.2, 1.2, -4.0), "look": Vector3(2.0, 1.5, -22.0), "drift": Vector3(0.6, 0, -2.0), "who": "Raka",
            "text": "Satu tahun sejak malam itu. Malam saat kami, Geng Sekolah, mengunci Arif di lab IPA... hanya untuk lelucon."},
        {"cam": Vector3(0, 1.6, -1.0), "look": Vector3(0, 1.4, -40), "who": "Raka",
            "text": "Dina nggak pernah percaya hantu. Tapi kalau dia ke sini sendirian...", "fx": "whisper"},
        {"cam": Vector3(0, 1.6, 0.8), "look": Vector3(0, 1.4, -20), "who": "Raka",
            "text": "Bertahanlah, Din. Aku datang.", "fx": "blackout"},
    ]

static func note(i: int) -> Array:
    match i:
        1:
            return [
                {"who": "Buku harian Arif (1/3)", "dur": 5.0,
                    "text": "\"Hari ke-41. Mereka menyebut diri Geng Sekolah. Setiap hari ada yang disembunyikan: sepatuku, bekalku, bukuku. Raka tertawa paling keras.\""},
                {"who": "Raka", "text": "Aku... memang tertawa. Aku pikir itu cuma bercanda.", "fx": "flicker"},
            ]
        2:
            return [
                {"who": "Catatan perpustakaan (2/3)", "dur": 5.0,
                    "text": "\"Hari ke-212. Aku lapor ke guru. Gengnya tahu. Mereka bilang malam ini mau 'main' di lab IPA. Katanya biar kita impas.\""},
                {"who": "Raka", "text": "Kami nggak pernah berniat... itu cuma lima menit. Katanya cuma lima menit.", "fx": "shake"},
            ]
        _:
            return [
                {"who": "Surat dari lab IPA (3/3)", "dur": 6.0,
                    "text": "\"Mereka mengunci pintunya dari luar. Lima menit jadi semalam. Aku berteriak sampai suaraku habis. Kalau ada yang membaca ini: aku menunggu di atap, tempat terakhir aku bisa melihat langit.\""},
                {"who": "Raka", "text": "Atap... Dina pasti ada di sana.", "fx": "creak"},
            ]

static func ghost_reveal(eye: Vector3, ghost_pos: Vector3) -> Array:
    return [
        {"cam": eye, "look": ghost_pos, "who": "Raka", "text": "Di sana... ada seseorang berdiri?", "fx": "flicker", "dur": 2.5},
        {"cam": eye, "look": ghost_pos, "drift": Vector3(0, 0, 0), "who": "Arif",
            "text": "...kamu datang juga, Raka.", "fx": "scare", "dur": 3.0},
        {"cam": eye, "look": ghost_pos, "who": "Raka",
            "text": "Arif?! Jangan mendekat! Senter... cahaya membuatnya melambat. Aku harus lari!", "dur": 3.0},
    ]

static func door_unlock() -> Array:
    return [
        {"cam": Vector3(0, 1.7, -46.0), "look": Vector3(0, 1.4, -62.0), "who": "Raka",
            "text": "Tiga catatan. Semuanya menunjuk ke atap.", "dur": 3.0},
        {"cam": Vector3(0, 1.7, -50.0), "look": Vector3(0, 1.4, -62.0), "who": "Raka",
            "text": "Pintu atap... terbuka sendiri. Dia ingin aku ke sana.", "fx": ["door", "shake"], "dur": 3.5},
        {"cam": Vector3(0, 1.6, -30.0), "look": Vector3(0, 1.4, -62.0), "who": "Raka",
            "text": "Lari ke pintu atap! Jangan sampai dia menyentuhku!", "fx": "blackout", "dur": 3.0},
    ]

static func ending() -> Array:
    return [
        {"cam": Vector3(0, 1.6, -60.0), "look": Vector3(0, 1.5, -50.0), "who": "Raka",
            "text": "Arif... maafkan kami. Kami yang mengunci pintu itu. Aku yang tertawa.", "fx": "ghost_end", "dur": 4.0},
        {"cam": Vector3(0, 1.6, -60.0), "look": Vector3(0, 1.5, -50.0), "who": "Arif",
            "text": "Aku menunggu. Setahun. Tidak ada yang datang membukakan pintunya.", "fx": "whisper", "dur": 4.0},
        {"cam": Vector3(0, 1.6, -60.0), "look": Vector3(0, 1.5, -50.0), "who": "Raka",
            "text": "Aku di sini sekarang. Aku akan ceritakan semuanya, kepada semua orang. Nama kamu akan diingat.", "dur": 4.5},
        {"cam": Vector3(0, 1.6, -60.0), "look": Vector3(0, 1.5, -50.0), "who": "Arif",
            "text": "...terima kasih.", "fx": ["blackout", "ghost_gone"], "dur": 3.0},
        {"black": true, "who": "", "dur": 6.0,
            "text": "Dina ditemukan selamat di atap, pingsan tapi tak terluka. Esok harinya Raka menceritakan kebenaran malam itu. Geng Sekolah dibubarkan, dan nama Arif akhirnya diingat."},
        {"black": true, "who": "", "text": "HORROR SCHOOL GANG\n\nTAMAT", "dur": 4.0},
    ]
