"""Generates the UI scripts ui/RadioStation.ui (the dialog) and ui/RadioIcon.ui
(the button that opens it) from a compact layout.

The attribute sets are copied from the game's own Audio Options dialog
(SimCity_1.dat, UI 0x96A006B0/0xCA53F06E) and the MySim combo box
(0x96A006B0/0x0A243D80), so the dialog looks like the rest of the game.
Run: python tools/make_ui.py  (then python tools/build_dat.py)
"""
from pathlib import Path

FLAGS = ("winflag_visible=yes winflag_enabled=yes winflag_moveable=yes winflag_sizeable=no winflag_sortable=no "
         "winflag_pbuff={pbuff} winflag_pbufftrans=yes winflag_pbufferase=yes winflag_pbuffvid=no "
         "winflag_alphablend={alpha} winflag_acceptfocus=yes winflag_mousetrans=no winflag_ignoremouse={ignore}")


def flags(pbuff="no", alpha="no", ignore="no"):
    return FLAGS.format(pbuff=pbuff, alpha=alpha, ignore=ignore)


def area(r):
    return "area=(%d,%d,%d,%d)" % r


def gen(id_, r):
    return ("<LEGACY clsid=GZWinGen iid=IGZWinGen id=0x%08x %s fillcolor=(0,0,0) %s image={46a006b0,144161e4} "
            "blttype=edge userdata=0 moveable=yes sizeable=no defaultkeys=yes closevisible=yes gobackvisible=no "
            "minmaxvisible=no closedisabled=no gobackdisabled=no minmaxdisabled=no titlebar=no fill=yes outline=no "
            "paint=yes sidebar=no gutters=(64,64) >" % (id_, area(r), flags(alpha="yes")))


def panel(r):
    return ("<LEGACY clsid=GZWinBMP iid=IGZWinBMP %s fillcolor=(0,0,0) %s image={46a006b0,144161ee} "
            "imagerect=(5,18,180,180) notify=no transparentbkg=yes edgeimage=yes >" % (area(r), flags(pbuff="yes")))


def header_bmp(r):
    return ("<LEGACY clsid=GZWinBMP iid=IGZWinBMP %s fillcolor=(0,0,0) winflag_visible=yes winflag_enabled=yes "
            "winflag_moveable=yes winflag_sizeable=no winflag_sortable=no winflag_pbuff=yes winflag_pbufftrans=yes "
            "winflag_pbufferase=yes winflag_pbuffvid=no winflag_alphablend=no winflag_acceptfocus=yes "
            "winflag_mousetrans=yes winflag_ignoremouse=yes image={46a006b0,144161e4} imagerect=(12,12,78,78) "
            "notify=no transparentbkg=yes edgeimage=yes >" % area(r))


def res(key):
    # captionres: the text comes from the game's LTEXT (already in the game's language)
    return "captionres={%08x,%08x} " % key if key else ""


def text(r, caption, font="GenBodyMedium", id_=None, color="(63,73,103)", wrapped="no", key=None):
    idpart = "id=0x%08x " % id_ if id_ else ""
    return ('<LEGACY clsid=GZWinText iid=IGZWinText %s%s fillcolor=(63,73,103) caption="%s" %s%s font=%s '
            'align=lefttop notify=no wrapped=%s opaque=no forecolor=%s bkgcolor=(63,73,103) gutters=(2,2) '
            'textoffsets=(0,0) >' % (idpart, area(r), caption, res(key), flags(ignore="yes"), font, wrapped, color))


def logo_frame(r):
    # Bordered frame like the game's playlist box (Audio Options).
    return ("<LEGACY clsid=GZWinFlatRect iid=IGZWinFlatRect %s fillcolor=(237,243,240) %s colorleft=(63,73,103) "
            "colortop=(63,73,103) colorright=(63,73,103) colorbottom=(63,73,103) style=left style=top style=right "
            "style=bottom >" % (area(r), flags(pbuff="yes")))


def logo_bitmap(id_, r):
    # Image set from code, like the MySim photo (0xEA9457BA); no image in the script.
    return ("<LEGACY clsid=GZWinBMP iid=IGZWinBMP id=0x%08x %s fillcolor=(237,243,240) %s imagerect=(0,0,%d,%d) "
            "notify=no transparentbkg=no edgeimage=no >" % (id_, area(r), flags(pbuff="yes"), r[2] - r[0], r[3] - r[1]))


def button(id_, r, caption, key=None, alpha="yes", gutters=(0, 0, 0, 0)):
    # Image: the game's button (SimCity_1.dat {46a006b0,144161eb}) with its
    # magenta colour key turned into real transparency (ui/RadioButton.png):
    # the colour key is only removed when the button is drawn into a pixel
    # buffer, which is not the case for a direct child of the dialog.
    return ('<LEGACY clsid=GZWinBtn iid=IGZWinBtn id=0x%08x %s fillcolor=(204,204,204) caption="%s" %s%s '
            'image={46a006b0,%08x} font=GenButton colorfontnormal=(63,73,103) colorfontdisabled=(102,102,102) '
            'colorfonthilited=(63,73,103) colorfontnormalbkg=(0,0,0) colorfontdisabledbkg=(0,0,0) '
            'colorfonthilitedbkg=(0,0,0) toggle=off triggerondown=off showcaption=yes fill=yes autosize=no '
            'wrapcaption=no shiftcaption=yes tips=no tipsdelay=no tipstimeout=no style=standard gutters=(%d,%d,%d,%d) '
            'tiptext="" tipoffsets=(0,0) tipflag=0x01000000 align=center btnclicksnd={ca47efd9,4a5c31d7} >'
            % ((id_, area(r), caption, res(key), flags(alpha=alpha), BUTTON_IMAGE) + tuple(gutters)))


def checkbox(id_, r):
    return ('<LEGACY clsid=GZWinBtn iid=IGZWinBtn id=0x%08x %s fillcolor=(204,204,204) %s '
            'image={46a006b0,14416245} font=GenBodyMedium colorfontnormal=(63,73,103) colorfontdisabled=(102,102,102) '
            'colorfonthilited=(63,73,103) colorfontnormalbkg=(0,0,0) colorfontdisabledbkg=(0,0,0) '
            'colorfonthilitedbkg=(0,0,0) toggle=on triggerondown=off showcaption=no fill=yes autosize=no '
            'wrapcaption=no shiftcaption=no tips=no tipsdelay=no tipstimeout=no style=radiocheck gutters=(10,3,10,3) '
            'tiptext="" tipoffsets=(0,0) tipflag=0x01000000 align=right btnclicksnd={ca4d1943,8a5c324a} >'
            % (id_, area(r), flags()))


def slider(id_, r):
    return ("<LEGACY clsid=GZWinSlider iid=IGZWinSlider id=0x%08x %s fillcolor=(0,0,0) %s minmaxvalue=(0,1000) "
            "direction=horizontal image={46a006b0,46a006a7} initvalue=0 >" % (id_, area(r), flags(pbuff="yes", alpha="yes")))


def combo(id_, r):
    return ("<LEGACY clsid=GZWinCombo iid=IGZWinCombo id=0x%08x %s fillcolor=(222,232,227) winflag_visible=yes "
            "winflag_enabled=yes winflag_moveable=no winflag_sizeable=no winflag_sortable=no winflag_pbuff=no "
            "winflag_pbufftrans=yes winflag_pbufferase=yes winflag_pbuffvid=no winflag_alphablend=yes "
            "winflag_acceptfocus=yes winflag_mousetrans=no winflag_ignoremouse=no font=GenBodyMedium "
            "colorfontnormal=(63,73,103) colorfontdisabled=(170,170,170) colorfonthilited=(255,255,255) "
            "highlightcolor=(17,34,102) editable=no outlinecolor=(0,0,0) initselection=0 "
            "combodownarrowrect=(0,0,64,15) combodowncolor=(204,204,204) buttongutter=1 gutters=(3,2) "
            'listelement="Automatic (game default)" >' % (id_, area(r)))


def flatrect(r):
    return ("<LEGACY clsid=GZWinFlatRect iid=IGZWinFlatRect %s fillcolor=(156,178,194) %s colorleft=(0,0,0) "
            "colortop=(0,0,0) colorright=(0,0,0) colorbottom=(0,0,0) style=nofill >" % (area(r), flags(pbuff="yes", alpha="yes")))


def icon_container(id_, r):
    # Invisible container: no image, no fill, no paint.
    return ("<LEGACY clsid=GZWinGen iid=IGZWinGen id=0x%08x %s fillcolor=(0,0,0) winflag_visible=yes "
            "winflag_enabled=yes winflag_moveable=no winflag_sizeable=no winflag_sortable=no winflag_pbuff=no "
            "winflag_pbufftrans=yes winflag_pbufferase=yes winflag_pbuffvid=no winflag_alphablend=yes "
            "winflag_acceptfocus=no winflag_mousetrans=yes winflag_ignoremouse=no blttype=tiled userdata=0 "
            "moveable=no sizeable=no defaultkeys=no closevisible=no gobackvisible=no minmaxvisible=no "
            "closedisabled=no gobackdisabled=no minmaxdisabled=no titlebar=no fill=no outline=no paint=no "
            "sidebar=no gutters=(0,0) >" % (id_, area(r)))


def icon_button(id_, r, image, tip):
    # Same attributes as the game's Audio Options toolbar button (0xA98F4F88), without toggle.
    return ('<LEGACY clsid=GZWinBtn iid=IGZWinBtn id=0x%08x %s fillcolor=(204,204,204) %s '
            'image={46a006b0,%08x} colorfontnormal=(0,0,0) colorfontdisabled=(0,0,0) colorfonthilited=(0,0,0) '
            'colorfontnormalbkg=(0,0,0) colorfontdisabledbkg=(0,0,0) colorfonthilitedbkg=(0,0,0) toggle=off '
            'triggerondown=off showcaption=no fill=yes autosize=no wrapcaption=no shiftcaption=yes tips=yes '
            'tipsdelay=no tipstimeout=no style=standard gutters=(0,0,0,0) tiptext="%s" tipoffsets=(0,0) '
            'tipflag=0x01000000 align=center btnclicksnd={ca47efd9,8a5c321b} >'
            % (id_, area(r), flags(pbuff="yes", alpha="yes"), image, tip))


# Window IDs: keep in sync with src/RadioDialog.cpp and src/RadioIcon.cpp
DIALOG, COMBO, PREV, NEXT, SKIP, NOW = 0x5AD10C60, 0x5AD10C61, 0x5AD10C62, 0x5AD10C63, 0x5AD10C64, 0x5AD10C65
MUSIC_CHECK, MUSIC_SLIDER, SOUND_CHECK, SOUND_SLIDER = 0x5AD10C66, 0x5AD10C67, 0x5AD10C68, 0x5AD10C69
ACCEPT, CANCEL, LOGO = 0x5AD10C6A, 0x5AD10C6B, 0x5AD10C6C
ICON_CONTAINER, ICON_BUTTON, ICON_IMAGE, BUTTON_IMAGE = 0x5AD10C70, 0x5AD10C71, 0x5AD10C72, 0x5AD10C73
SONG, STATION_TEXT = 0x5AD10C6D, 0x5AD10C6E

# Game LTEXT (SimCityLocale.DAT) reused through captionres
TXT_RADIO_STATION = (0x0A554AE0, 0x8A5EA69F)
TXT_VOLUME = (0x6A231EAA, 0x8BF5791D)
TXT_MUSIC = (0x6A231EAA, 0x4A602453)
TXT_SOUND = (0x0A554AF5, 0x6A6CD407)
TXT_ACCEPT = (0x0A554AE8, 0xEA6CD8E7)
TXT_CANCEL = (0x6A231EAA, 0x6A56B0BB)


STATION_GUTTERS = (0, 0, 0, 2)


def tree():
    # Every control that sends commands is a direct child of the dialog: a
    # GZWinBMP panel does not pass its children's commands on to the dialog's
    # window procedure (only the combo box, a direct child, worked in 0.1.0-rc.2).
    # The panels only hold the background, the static texts and the logo.
    # 354 px wide (330 up to 1.1.0) so that longer translations of the buttons fit,
    # such as "Überspringen" (German "Skip Song").
    station_panel = (5, 18)
    volume_panel = (5, 226)

    def at(panel, r):
        return (r[0] + panel[0], r[1] + panel[1], r[2] + panel[0], r[3] + panel[1])

    return [
        gen(DIALOG, (0, 0, 354, 386)), [
            # Station panel: logo on the left, station list and "now playing" on the right
            panel((5, 18, 343, 222)), [
                text((15, 22, 319, 46), "Station", font="GenSubHeader", id_=STATION_TEXT),
                logo_frame((18, 52, 120, 154)),
                logo_bitmap(LOGO, (21, 55, 117, 151)),       # 96 x 96 = StationLogo::kSize
                text((130, 82, 320, 116), "Now playing: -", id_=NOW, wrapped="yes"),
                text((130, 118, 320, 154), "-", id_=SONG, wrapped="yes", font="GenBodyLight"),
            ],
            # Volume panel
            panel((5, 226, 343, 340)), [
                text((15, 20, 319, 44), "Volume", font="GenSubHeader", key=TXT_VOLUME),
                text((44, 53, 169, 71), "Music", key=TXT_MUSIC),
                text((44, 84, 169, 102), "Sound", key=TXT_SOUND),
            ],
            # Title
            header_bmp((16, 6, 335, 34)), [
                text((0, 0, 319, 28), "Radio Station", font="GenHeader", color="(68,85,102)", key=TXT_RADIO_STATION),
            ],
            # Controls (dialog coordinates)
            combo(COMBO, at(station_panel, (130, 52, 320, 72))),
            # Previous / next station: the captions say "station" because they do
            # not change the song. "< Station" / "Station >" come from the LTEXT
            # (no angle brackets in the script, which uses them for its tags).
            # 28 px tall: a 2 px bottom gutter (left, top, right, bottom) centres the
            # caption 1 px higher, like on the 30 px Accept / Cancel buttons.
            button(PREV, at(station_panel, (20, 164, 104, 192)), "Prev Station", gutters=STATION_GUTTERS),
            button(NEXT, at(station_panel, (114, 164, 198, 192)), "Next Station", gutters=STATION_GUTTERS),
            button(SKIP, at(station_panel, (208, 164, 318, 192)), "Skip Song", gutters=STATION_GUTTERS),
            checkbox(MUSIC_CHECK, at(volume_panel, (24, 52, 42, 74))),
            slider(MUSIC_SLIDER, at(volume_panel, (172, 54, 326, 72))),
            checkbox(SOUND_CHECK, at(volume_panel, (24, 82, 43, 104))),
            slider(SOUND_SLIDER, at(volume_panel, (172, 84, 326, 102))),
            # Accept / Cancel over a pixel-buffered rectangle, like the game's
            # Audio Options; the buttons stay direct children of the dialog.
            flatrect((9, 348, 345, 378)),
            button(ACCEPT, (9, 348, 171, 378), "Accept", key=TXT_ACCEPT),
            button(CANCEL, (183, 348, 345, 378), "Cancel", key=TXT_CANCEL),
        ],
    ]


def icon_tree():
    return [
        icon_container(ICON_CONTAINER, (0, 0, 40, 40)), [
            icon_button(ICON_BUTTON, (0, 0, 40, 40), ICON_IMAGE,
                        "Radio Station|Choose the radio station and set the music and sound volumes."),
        ],
    ]


def emit(items, depth, out):
    for item in items:
        if isinstance(item, list):
            out.append("   " * depth + "<CHILDREN>")
            emit(item, depth + 1, out)
            out.append("   " * depth + "</CHILDREN>")
        else:
            out.append("   " * depth + item)


def write(name, items):
    lines = ["# Generated by tools/make_ui.py (SC4Radio-Station)"]
    emit(items, 0, lines)
    path = Path(__file__).resolve().parent.parent / "ui" / name
    path.write_bytes(("\r\n".join(lines) + "\r\n").encode("latin1"))
    print("wrote", path)


if __name__ == "__main__":
    write("RadioStation.ui", tree())
    write("RadioIcon.ui", icon_tree())
