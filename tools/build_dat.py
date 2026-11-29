"""Packs the UI scripts into SC4RadioStation.dat (DBPF 1.0, index 7.0, uncompressed).

Run: python tools/build_dat.py
"""
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# (type, group, instance, file) - keep in sync with src/RadioDialog.cpp and src/RadioIcon.cpp
RESOURCES = [
    (0x00000000, 0x96A006B0, 0x5AD10C60, ROOT / "ui" / "RadioStation.ui"),   # dialog script
    (0x00000000, 0x96A006B0, 0x5AD10C70, ROOT / "ui" / "RadioIcon.ui"),      # button script
    (0x856DDBAC, 0x46A006B0, 0x5AD10C72, ROOT / "ui" / "RadioIcon.png"),     # button image (4 frames)
    (0x856DDBAC, 0x46A006B0, 0x5AD10C73, ROOT / "ui" / "RadioButton.png"),   # dialog buttons (4 frames)
]


# The plugin's own texts (LTEXT, type 0x2026960B). English is in TEXT_GROUP, a
# translation in TEXT_GROUP + language ID, as the game's localized string
# loader expects. Keep in sync with src/Localization.h.
LTEXT_TYPE = 0x2026960B
TEXT_GROUP = 0x5AD10C80
# Offset from TEXT_GROUP = the game's language ID (cIGZLanguageManager). 0 = default
# (English, also used for UK English, 2, which has no texts of its own).
LANGUAGES = {
    "en": 0, "fr": 3, "de": 4, "it": 5, "es": 6, "nl": 7, "da": 8, "sv": 9, "no": 10, "fi": 11,
    "ru": 13, "pt": 14, "ja": 15, "pl": 16, "zh-CN": 17, "zh-TW": 18, "th": 19, "ko": 20,
}
# German by Andreas Roth; the other translations are ready for review by native speakers.
# Keep "Skip Song" within about 110 px and "< Station" / "Station >" within about 84 px
# in the game's button font (see tools/make_ui.py).
TEXTS = {
    1: {"en": "Station", "fr": "Station", "de": "Sender", "it": "Stazione", "es": "Emisora", "nl": "Zender",
        "da": "Station", "sv": "Kanal", "no": "Kanal", "fi": "Asema", "ru": "Станция", "pt": "Estação",
        "ja": "放送局", "pl": "Stacja", "zh-CN": "电台", "zh-TW": "電台", "th": "สถานี", "ko": "방송국"},
    2: {"en": "< Station", "fr": "< Station", "de": "< Sender", "it": "< Stazione", "es": "< Emisora",
        "nl": "< Zender", "da": "< Station", "sv": "< Kanal", "no": "< Kanal", "fi": "< Asema", "ru": "< Станция",
        "pt": "< Estação", "ja": "< 前の局", "pl": "< Stacja", "zh-CN": "< 上一台", "zh-TW": "< 上一台",
        "th": "< สถานี", "ko": "< 이전"},
    3: {"en": "Station >", "fr": "Station >", "de": "Sender >", "it": "Stazione >", "es": "Emisora >",
        "nl": "Zender >", "da": "Station >", "sv": "Kanal >", "no": "Kanal >", "fi": "Asema >", "ru": "Станция >",
        "pt": "Estação >", "ja": "次の局 >", "pl": "Stacja >", "zh-CN": "下一台 >", "zh-TW": "下一台 >",
        "th": "สถานี >", "ko": "다음 >"},
    4: {"en": "Skip Song", "fr": "Passer", "de": "Überspringen", "it": "Salta brano", "es": "Saltar",
        "nl": "Overslaan", "da": "Spring over", "sv": "Hoppa över", "no": "Hopp over", "fi": "Ohita",
        "ru": "Пропустить", "pt": "Pular", "ja": "スキップ", "pl": "Pomiń", "zh-CN": "跳过", "zh-TW": "跳過",
        "th": "ข้าม", "ko": "건너뛰기"},
    5: {"en": "Now playing:", "fr": "En cours :", "de": "Derzeit abgespielt:", "it": "In onda:",
        "es": "Sonando:", "nl": "Speelt nu:", "da": "Spiller nu:", "sv": "Spelas nu:", "no": "Spilles nå:",
        "fi": "Soi nyt:", "ru": "Сейчас играет:", "pt": "Tocando agora:", "ja": "再生中:", "pl": "Teraz gra:",
        "zh-CN": "正在播放：", "zh-TW": "正在播放：", "th": "กำลังเล่น:", "ko": "재생 중:"},
    6: {"en": "Automatic (game default)", "fr": "Automatique (par défaut)", "de": "Automatisch (Standard)",
        "it": "Automatica (come nel gioco)", "es": "Automática (predeterminada)", "nl": "Automatisch (standaard)",
        "da": "Automatisk (standard)", "sv": "Automatisk (standard)", "no": "Automatisk (standard)",
        "fi": "Automaattinen (oletus)", "ru": "Автоматически (по умолчанию)", "pt": "Automático (padrão)",
        "ja": "自動 (ゲームの標準)", "pl": "Automatycznie (domyślnie)", "zh-CN": "自动（游戏默认）",
        "zh-TW": "自動（遊戲預設）", "th": "อัตโนมัติ (ค่าเริ่มต้น)", "ko": "자동 (게임 기본값)"},
    7: {"en": "Radio Station|Choose the radio station and set the music and sound volumes.",
        "fr": "Station de radio|Choisissez la station de radio et réglez le volume de la musique et des sons.",
        "de": "Radiosender|Wähle den Radiosender aus und stelle die Musik- und Sound-Lautstärke ein.",
        "it": "Stazione radio|Scegli la stazione radio e regola il volume della musica e degli effetti sonori.",
        "es": "Emisora de radio|Elige la emisora de radio y ajusta el volumen de la música y de los sonidos.",
        "nl": "Radiozender|Kies de radiozender en stel het volume van muziek en geluid in.",
        "da": "Radiostation|Vælg radiostationen, og indstil lydstyrken for musik og lyd.",
        "sv": "Radiokanal|Välj radiokanal och ställ in volymen för musik och ljud.",
        "no": "Radiokanal|Velg radiokanal og still inn volumet for musikk og lyd.",
        "fi": "Radioasema|Valitse radioasema ja säädä musiikin ja äänien voimakkuus.",
        "ru": "Радиостанция|Выберите радиостанцию и настройте громкость музыки и звуков.",
        "pt": "Estação de rádio|Escolha a estação de rádio e ajuste o volume da música e dos sons.",
        "ja": "ラジオ局|ラジオ局を選び、音楽と効果音の音量を設定します。",
        "pl": "Stacja radiowa|Wybierz stację radiową i ustaw głośność muzyki i dźwięków.",
        "zh-CN": "电台|选择电台并调整音乐和音效的音量。",
        "zh-TW": "電台|選擇電台並調整音樂和音效的音量。",
        "th": "สถานีวิทยุ|เลือกสถานีวิทยุและปรับระดับเสียงเพลงและเสียงประกอบ",
        "ko": "라디오 방송국|라디오 방송국을 선택하고 음악과 효과음 볼륨을 조절합니다."},
    8: {lang: "-" for lang in LANGUAGES},
}


def ltext(text):
    # LTEXT: character count, 0x1000 (UTF-16), UTF-16LE characters
    return struct.pack("<HH", len(text), 0x1000) + text.encode("utf-16-le")


def resources():
    for type_, group, instance, file in RESOURCES:
        yield type_, group, instance, file.read_bytes()
    for instance, texts in TEXTS.items():
        for lang, offset in LANGUAGES.items():
            yield LTEXT_TYPE, TEXT_GROUP + offset, instance, ltext(texts[lang])


def build(path):
    header_size = 96
    body = bytearray()
    index = bytearray()
    count = 0
    for type_, group, instance, data in resources():
        count += 1
        index += struct.pack("<IIIII", type_, group, instance, header_size + len(body), len(data))
        body += data
    header = bytearray(header_size)
    header[0:4] = b"DBPF"
    struct.pack_into("<II", header, 0x04, 1, 0)                      # file version 1.0
    struct.pack_into("<IIIII", header, 0x20, 7, count, header_size + len(body), len(index), 0)
    path.write_bytes(bytes(header) + bytes(body) + bytes(index))
    print("wrote", path, count, "resource(s)")


if __name__ == "__main__":
    build(ROOT / "SC4RadioStation.dat")
