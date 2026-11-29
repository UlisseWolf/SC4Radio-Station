"""Builds the manual 'Creating a Radio Station' (PDF) for SC4Radio-Station.

Run: python tools/make_manual.py docs/Creating-a-Radio-Station.pdf  (needs ReportLab and the DejaVu fonts)
"""
import sys
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.enums import TA_LEFT, TA_CENTER
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Table, TableStyle,
                                Preformatted, PageBreak, Image, KeepTogether, NextPageTemplate, CondPageBreak)
from reportlab.platypus.tableofcontents import TableOfContents

D = "/usr/share/fonts/truetype/dejavu/"
pdfmetrics.registerFont(TTFont("Sans", D + "DejaVuSans.ttf"))
pdfmetrics.registerFont(TTFont("Sans-Bold", D + "DejaVuSans-Bold.ttf"))
pdfmetrics.registerFont(TTFont("Sans-Italic", D + "DejaVuSans-Oblique.ttf"))
pdfmetrics.registerFont(TTFont("Sans-BoldItalic", D + "DejaVuSans-BoldOblique.ttf"))
pdfmetrics.registerFont(TTFont("Mono", D + "DejaVuSansMono.ttf"))
pdfmetrics.registerFontFamily("Sans", normal="Sans", bold="Sans-Bold", italic="Sans-Italic", boldItalic="Sans-BoldItalic")

NAVY = colors.Color(63 / 255, 73 / 255, 103 / 255)
SLATE = colors.Color(68 / 255, 85 / 255, 102 / 255)
PANEL = colors.Color(237 / 255, 243 / 255, 240 / 255)
BLUE = colors.Color(156 / 255, 178 / 255, 194 / 255)
LINE = colors.Color(200 / 255, 210 / 255, 218 / 255)
TIP = colors.Color(232 / 255, 241 / 255, 233 / 255)
WARN = colors.Color(252 / 255, 241 / 255, 226 / 255)

body = ParagraphStyle("body", fontName="Sans", fontSize=10, leading=14.5, textColor=colors.Color(.15, .17, .22),
                      spaceAfter=6)
small = ParagraphStyle("small", parent=body, fontSize=8.5, leading=12)
cell = ParagraphStyle("cell", parent=body, fontSize=9, leading=12.5, spaceAfter=0)
cellb = ParagraphStyle("cellb", parent=cell, fontName="Sans-Bold", textColor=colors.white)
h1 = ParagraphStyle("h1", fontName="Sans-Bold", fontSize=17, leading=22, textColor=NAVY, spaceBefore=4, spaceAfter=10, keepWithNext=1)
h2 = ParagraphStyle("h2", fontName="Sans-Bold", fontSize=12.5, leading=17, textColor=SLATE, spaceBefore=10,
                    spaceAfter=5, keepWithNext=1)
lead = ParagraphStyle("lead", fontName="Sans", fontSize=10, leading=14.5, textColor=colors.Color(.15, .17, .22), spaceAfter=6, keepWithNext=1)
bullet = ParagraphStyle("bullet", parent=body, leftIndent=14, bulletIndent=3, spaceAfter=3)
code = ParagraphStyle("code", fontName="Mono", fontSize=8.6, leading=12, textColor=colors.Color(.12, .14, .2))
toc1 = ParagraphStyle("toc1", fontName="Sans", fontSize=10.5, leading=19, leftIndent=0, textColor=NAVY)


class Doc(BaseDocTemplate):
    def __init__(self, path):
        super().__init__(path, pagesize=A4, leftMargin=22 * mm, rightMargin=22 * mm, topMargin=24 * mm,
                         bottomMargin=22 * mm, title="Creating a Radio Station - SC4Radio-Station",
                         author="SC4Radio-Station", subject="How to create a custom radio station for SimCity 4")
        fr = Frame(self.leftMargin, self.bottomMargin, self.width, self.height, id="f")
        self.addPageTemplates([PageTemplate("cover", [fr], onPage=self.cover),
                               PageTemplate("page", [fr], onPage=self.page)])
        self.chapter = 0

    def afterFlowable(self, f):
        if isinstance(f, Paragraph) and f.style.name == "h1":
            key = "h%d" % id(f)
            self.canv.bookmarkPage(key)
            self.canv.addOutlineEntry(f.getPlainText(), key, 0)
            self.notify("TOCEntry", (0, f.getPlainText(), self.page, key))

    def cover(self, c, d):
        w, h = A4
        c.saveState()
        c.setFillColor(NAVY)
        c.rect(0, h - 120 * mm, w, 120 * mm, stroke=0, fill=1)
        c.setFillColor(BLUE)
        c.rect(0, h - 123 * mm, w, 3 * mm, stroke=0, fill=1)
        c.setFillColor(colors.white)
        c.setFont("Sans", 11)
        c.drawString(22 * mm, h - 40 * mm, "SC4Radio-Station  ·  SimCity 4 Deluxe / Rush Hour 1.1.641")
        c.setFont("Sans-Bold", 30)
        c.drawString(22 * mm, h - 62 * mm, "Creating a Radio Station")
        c.setFont("Sans", 14)
        c.drawString(22 * mm, h - 74 * mm, "A step-by-step manual for custom stations")
        c.setFont("Sans", 9)
        c.setFillColor(BLUE)
        c.drawString(22 * mm, 16 * mm, "github.com/UlisseWolf/SC4Radio-Station")
        c.drawRightString(w - 22 * mm, 16 * mm, "Manual for plugin version 1.3.0")
        c.restoreState()

    def page(self, c, d):
        w, h = A4
        c.saveState()
        c.setStrokeColor(LINE)
        c.setLineWidth(.6)
        c.line(22 * mm, h - 15 * mm, w - 22 * mm, h - 15 * mm)
        c.setFont("Sans", 8)
        c.setFillColor(SLATE)
        c.drawString(22 * mm, h - 12.5 * mm, "Creating a Radio Station")
        c.drawRightString(w - 22 * mm, h - 12.5 * mm, "SC4Radio-Station")
        c.drawCentredString(w / 2, 12 * mm, str(d.page))
        c.restoreState()


def P(t, s=body):
    return Paragraph(t, s)


def bullets(items):
    return [Paragraph(i, bullet, bulletText="•") for i in items]


def steps(items):
    return [Paragraph(i, bullet, bulletText="%d." % (n + 1)) for n, i in enumerate(items)]


def C(t):
    return "<font face='Mono' size='8.8'>%s</font>" % t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def box(text, kind="tip"):
    label, bg, bar = {"tip": ("Tip", TIP, colors.Color(.36, .6, .4)),
                      "note": ("Note", PANEL, BLUE),
                      "warn": ("Important", WARN, colors.Color(.85, .55, .2))}[kind]
    t = Table([[P("<b>%s.</b> %s" % (label, text), cell)]], colWidths=[166 * mm])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), bg), ("LINEBEFORE", (0, 0), (0, -1), 3, bar),
                           ("LEFTPADDING", (0, 0), (-1, -1), 9), ("RIGHTPADDING", (0, 0), (-1, -1), 9),
                           ("TOPPADDING", (0, 0), (-1, -1), 6), ("BOTTOMPADDING", (0, 0), (-1, -1), 7)]))
    return KeepTogether([Spacer(1, 3), t, Spacer(1, 7)])


def codeblock(text):
    t = Table([[Preformatted(text, code)]], colWidths=[166 * mm])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), colors.Color(.96, .97, .975)),
                           ("BOX", (0, 0), (-1, -1), .6, LINE),
                           ("LEFTPADDING", (0, 0), (-1, -1), 9), ("TOPPADDING", (0, 0), (-1, -1), 7),
                           ("BOTTOMPADDING", (0, 0), (-1, -1), 7)]))
    return KeepTogether([Spacer(1, 2), t, Spacer(1, 8)])


def table(rows, widths):
    data = [[P(c, cellb) for c in rows[0]]] + [[P(c, cell) for c in r] for r in rows[1:]]
    t = Table(data, colWidths=[w * mm for w in widths], repeatRows=1)
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, 0), NAVY), ("VALIGN", (0, 0), (-1, -1), "TOP"),
                           ("ROWBACKGROUNDS", (0, 1), (-1, -1), [colors.white, PANEL]),
                           ("BOX", (0, 0), (-1, -1), .6, LINE), ("INNERGRID", (0, 0), (-1, -1), .4, LINE),
                           ("LEFTPADDING", (0, 0), (-1, -1), 6), ("RIGHTPADDING", (0, 0), (-1, -1), 6),
                           ("TOPPADDING", (0, 0), (-1, -1), 4), ("BOTTOMPADDING", (0, 0), (-1, -1), 5)]))
    return KeepTogether([Spacer(1, 2), t, Spacer(1, 9)])


def build(out, screenshot):
    s = [NextPageTemplate("page"), PageBreak()]

    toc = TableOfContents()
    toc.levelStyles = [toc1]
    toc.dotsMinLevel = 0
    s += [P("Contents", ParagraphStyle("ct", parent=h1)), toc, PageBreak()]

    # 1
    s += [P("1. Introduction", h1),
          P("SimCity 4 normally chooses the music for you: the <i>Region</i> station plays in the region view and the "
            "<i>Mayor</i> station in a city. The SC4Radio-Station plugin lets you pick the station yourself and "
            "adds any number of <b>custom stations</b>. A custom station is nothing more than a folder of audio "
            "files: no INI, DAT or ID file to write, and no change to the plugin's interface. The station appears "
            "in the Radio Station dialog with its name, its logo and the title of the song that is playing."),
          P("This manual explains, in detail, how to build a station from scratch: preparing the audio files, "
            "choosing the order of the songs, adding a logo, testing it in game and sharing it with other players."),
          P("What you need", h2)]
    s += bullets(["SimCity 4 Deluxe or Rush Hour, <b>version 1.1.641</b> (the Steam and GOG versions are 641).",
                  "SC4Radio-Station installed: " + C("SC4RadioStation.dll") + ", " + C("SC4RadioStation.dat") +
                  " and " + C("SC4RadioStation.ini") + " at the top level of " + C("Documents\\SimCity 4\\Plugins") + ".",
                  "Music turned on in the game's Audio Options.",
                  "Audio files you are allowed to use (MP3 is recommended).",
                  "Optional: a tag editor such as Mp3tag or MusicBrainz Picard, an image editor for the logo, and "
                  "an archiver (7-Zip or Windows' own) to share the station."])
    s += [P("Contents of this manual", h2)]
    s += bullets(["<b>Chapter 2</b> builds a working station in five minutes.",
                  "<b>Chapters 3 to 8</b> explain each part in depth: the folder, the audio files, the name, the "
                  "song order, the song titles and the logo.",
                  "<b>Chapters 9 to 13</b> cover the optional DJ, jingle and commercial folders, testing, sharing, "
                  "station packs (one file for a whole station) "
                  "and troubleshooting.",
                  "<b>Chapter 14</b> is a one-page checklist."])

    # 2
    s += [CondPageBreak(70 * mm), P("2. Quick start", h1),
          P("The fastest way to a working station. Each step is explained in the following chapters.")]
    s += steps(["Open your Plugins folder: " + C("Documents\\SimCity 4\\Plugins") + ". If the folder "
                + C("085-radio-stations") + " is not there yet, start the game once with the plugin installed "
                "(it creates the folder), or create it yourself.",
                "Inside " + C("085-radio-stations") + ", create a folder named after your station, for example "
                + C("Jazz FM") + ".",
                "Copy your MP3 files <b>directly</b> into " + C("Jazz FM") + " (not into a subfolder).",
                "Optional: copy a square image into the same folder and name it " + C("logo.png") + ".",
                "Start SimCity 4, open a region or a city, click the radio button in the top-right corner of the "
                "game window and choose <b>Jazz FM</b> in the station list. Click <b>Accept</b>."])
    s += [Spacer(1, 4), codeblock("Documents\\SimCity 4\\Plugins\\\n"
                                  "├── SC4RadioStation.dll\n"
                                  "├── SC4RadioStation.dat\n"
                                  "├── SC4RadioStation.ini\n"
                                  "└── 085-radio-stations\\\n"
                                  "    └── Jazz FM\\\n"
                                  "        ├── logo.png\n"
                                  "        ├── 01 - Morning Blue.mp3\n"
                                  "        ├── 02 - Late Train.mp3\n"
                                  "        └── 03 - Night Walk.mp3")]
    if screenshot:
        img = Image(screenshot, width=72 * mm, height=72 * mm * 424 / 384)
        cap = P("<i>The Radio Station dialog with a custom station: the logo comes from the station folder, the "
                "name from the folder name, the song line from the MP3 tags.</i>", small)
        t = Table([[img, cap]], colWidths=[78 * mm, 88 * mm])
        t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "MIDDLE"), ("LEFTPADDING", (1, 0), (1, 0), 10)]))
        s += [Spacer(1, 4), t]
    s += [box("New stations are found when the game starts. If the game is already running, close it and start "
              "it again after adding or renaming a station.", "note")]

    # 3
    s += [CondPageBreak(70 * mm), P("3. Where stations live", h1),
          P("Every custom station is a subfolder of " + C("085-radio-stations") + " in your <b>user</b> Plugins "
            "folder. The plugin looks for stations there and nowhere else."),
          codeblock("Documents\\SimCity 4\\Plugins\\085-radio-stations\\\n"
                    "├── Jazz FM\\              <- one station\n"
                    "│   ├── logo.png\n"
                    "│   └── *.mp3\n"
                    "└── Rock City\\            <- another station\n"
                    "    ├── *.mp3\n"
                    "    ├── DJ\\               optional (chapter 9)\n"
                    "    ├── Jingle\\           optional\n"
                    "    └── Commercials\\      optional"),
          P("Rules", h2)]
    s += bullets(["A folder becomes a station when it contains at least one audio file <b>directly</b> inside it. "
                  "Folders without audio files are ignored (the log says so).",
                  "Only one level is scanned: " + C("085-radio-stations\\Jazz FM") + " is a station, "
                  + C("085-radio-stations\\Jazz\\FM") + " is not.",
                  "Do not put the music in a " + C("Music\\") + " subfolder, as the game's own stations do. The "
                  "plugin reads the music from the station folder itself and writes a reminder in the log if it "
                  "finds the files in " + C("Music\\") + ".",
                  "There is no limit on the number of stations; each one adds an entry to the station list."])
    s += [P("Why 085?", h2),
          P("The number follows the convention of <b>sc4pac</b>, the SimCity 4 plugin manager: folders with an even "
            "number belong to sc4pac, folders with an odd number are for files installed by hand and are never "
            "touched by it. Stations in " + C("085-radio-stations") + " are therefore safe when sc4pac installs or "
            "updates other plugins.")]
    s += [box("The game's own stations, <i>Region</i> and <i>Mayor</i>, stay in the game folder "
              "(" + C("SimCity 4\\Radio\\Stations") + ") and keep working as before. Do not add files there: use "
              + C("085-radio-stations") + ".", "note")]

    # 4
    s += [CondPageBreak(70 * mm), P("4. Preparing the audio files", h1),
          P("The station plays the audio types supported by the game's radio:"),
          table([["Type", "Extension", "Notes"],
                 ["MP3", C(".mp3"), "Recommended. Small files, and the plugin reads title, artist and track "
                                     "number from their tags."],
                 ["WAV", C(".wav"), "Works, but files are large and have no tags: the file name is shown and "
                                     "used for the order."],
                 ["XA", C(".xa"), "EA's audio format, used by the game's own music."],
                 ["Playlists", C(".m3u") + ", " + C(".pls"), "Read by the game's radio like in its own stations."]],
                [24, 30, 112]),
          box("Use only music you have the right to use and share: your own recordings, music you bought for "
              "personal use (do not redistribute it), or tracks under a licence that allows sharing, such as "
              "Creative Commons. Check the licence before publishing a station.", "warn"),
          P("Recommended MP3 settings", h2),
          P("These settings were tested in game and give good quality at a reasonable size:"),
          table([["Setting", "Value"],
                 ["Sample rate", "44.1 kHz"],
                 ["Bit rate", "128 to 320 kbit/s, constant bit rate (CBR)"],
                 ["Channels", "Stereo"],
                 ["Tags", "ID3v2.3 (with title, artist and track number)"]], [50, 116]),
          P("Variable bit rate (VBR) files and other sample rates are handled by the game's decoder, but they have "
            "not been tested with this plugin. If a file does not play, convert it to the settings above."),
          P("Converting files with FFmpeg", h2),
          P("FFmpeg is a free command-line converter. This command converts one file to a 192 kbit/s CBR MP3 at "
            "44.1 kHz and keeps its tags:", lead),
          codeblock('ffmpeg -i "input.flac" -ar 44100 -ac 2 -b:a 192k -id3v2_version 3 "01 - Song.mp3"'),
          P("To convert every FLAC file of a folder at once, in the Windows command prompt:", lead),
          codeblock('for %f in (*.flac) do ffmpeg -i "%f" -ar 44100 -ac 2 -b:a 192k ^\n    -id3v2_version 3 "%~nf.mp3"'),
          P("Loudness", h2),
          P("Songs taken from different albums often play at very different volumes. Normalising them keeps the "
            "station even, so that the music volume slider does not need to be touched between songs. Tools such "
            "as MP3Gain or FFmpeg's " + C("loudnorm") + " filter can do this before you copy the files.")]

    # 5
    s += [CondPageBreak(70 * mm), P("5. Naming the station", h1),
          P("The <b>folder name is the station name</b>. It appears in the station list of the dialog, in the "
            "\"Now playing\" line and in the log, and it is the name you type in the " + C("Radio <station>") +
            " cheat."),
          P("Good names", h2)]
    s += bullets(["Short and readable: " + C("Jazz FM") + ", " + C("Radio Napoli") + ", " + C("80s Hits") +
                  ". About 20 characters fit comfortably in the station list.",
                  "Letters, digits, spaces, hyphens and the accented letters of your Windows language "
                  "(" + C("Caffè Italia") + ") are fine.",
                  "Avoid characters outside your Windows code page (for example Japanese or emoji on a European "
                  "system): the game reads folder names with the old Windows character functions.",
                  "Each station needs its own folder name; two stations with the same name are confusing in the list."])
    s += [P("The hidden .id file", h2),
          P("The game identifies every station by a 4-character code taken from the name of a " + C(".id") +
            " file in the station folder (the game's own stations use " + C("krgn") + " for Region and " +
            C("kmay") + " for Mayor). You do not need to create it: at the first start the plugin writes a hidden, "
            "empty " + C(".id") + " file in each new station folder, and renames it if two stations would get the "
            "same code."),
          P("The code is shown in the log next to the station name and can be used in the cheat box, for example "
            + C("Radio j4zf") + ". Leave the file where it is: deleting it is harmless (a new one is created), but "
            "the code may change, and with it a station saved by its code in the INI."),
          box("Renaming a station folder changes its name. If that station was saved in " +
              C("SC4RadioStation.ini") + " (" + C("Station=") + " line), choose it again in the dialog after "
              "the restart.", "tip")]

    # 6
    s += [CondPageBreak(70 * mm), P("6. Choosing the order of the songs", h1),
          P("The game itself shuffles each station's songs at random every time the station starts. The plugin "
            "replaces that with a <b>fixed order</b>: the station starts with the first song, plays them all in "
            "order and then starts again from the first. Skip Song moves to the next song in the same order."),
          P("How the order is decided", h2),
          P("With the default setting " + C("SongOrder=track") + " the songs are sorted in three groups:")]
    s += steps(["Files with a <b>track number in their ID3 tags</b>, by disc number (if set) and then by track "
                "number. A properly tagged album plays in album order with no renaming at all.",
                "Files without a track number, by the <b>number at the start of the file name</b>: "
                + C("01 - Intro.mp3") + ", " + C("02 - First song.mp3") + ", " + C("3 Third.mp3") + ".",
                "Files with neither, after the others, in <b>alphabetical order</b> of the file name."])
    s += [P("Within each group, files with the same number are sorted by name. Names are compared without "
            "regard to upper or lower case, and numbers inside names by value, so " + C("2") + " comes before "
            + C("10") + "."),
          P("Example", h2),
          table([["File", "Track tag", "Plays"],
                 [C("Vincenzo Salvia - Auto Radio.mp3"), "1", "1st"],
                 [C("Vincenzo Salvia - Suitcase in the night.mp3"), "2", "2nd"],
                 [C("Vincenzo Salvia - Positano-Sorrento.mp3"), "3", "3rd"],
                 [C("05 - Bonus.mp3"), "none", "after the tagged songs, as number 5"],
                 [C("Station ID.mp3"), "none", "last (no number at all)"]], [86, 24, 56]),
          P("Method A: set the track numbers in the tags (recommended)", h2)]
    s += steps(["Open the station folder in a tag editor such as Mp3tag.",
                "Select all the files and sort them in the order you want.",
                "Use the tool's auto-numbering function (in Mp3tag: <i>Tools - Auto-numbering wizard</i>) to fill "
                "the <i>Track</i> field with 1, 2, 3, ...",
                "Save. The order is read again whenever the game reorders the station."])
    s += [P("Method B: number the file names", h2),
          P("If you prefer not to touch the tags, rename the files with a number in front. Use two digits "
            "(" + C("01") + " ... " + C("99") + ") so that the files also look ordered in Windows Explorer:", lead),
          codeblock("01 - Opening Theme.mp3\n02 - City Lights.mp3\n03 - Rush Hour.mp3\n...\n10 - Goodnight.mp3"),
          box("A track number in the tags has priority over the number in the file name. If a file is in the "
              "wrong place, check its <i>Track</i> tag: an old track number from another album may still be there.",
              "tip"),
          P("Other orders", h2),
          table([[C("SongOrder") + " value", "Order"],
                 [C("track"), "Default. Track tag, then the number in the file name, then the name."],
                 [C("alphabetical"), "File name only; tags are ignored."],
                 [C("shuffle"), "The game's original random order, reshuffled every time the station starts."]],
                [40, 126]),
          P("The setting is in " + C("SC4RadioStation.ini") + ", next to the DLL, and applies to every station "
            "(custom and the game's own). Restart the game after changing it.")]

    # 7
    s += [CondPageBreak(70 * mm), P("7. Song titles in the dialog", h1),
          P("While the dialog is open, the line under \"Now playing\" shows the song that is playing as "
            "<b>Title - Artist</b>, refreshed every second. The plugin reads them from the file:")]
    s += steps(["ID3v2 tags (versions 2.2, 2.3 and 2.4): the <i>Title</i> (TIT2) and <i>Artist</i> (TPE1) fields.",
                "Otherwise the older ID3v1 tag at the end of the file.",
                "Otherwise the file name without the extension."])
    s += [P("To get clean titles, fill the <i>Title</i> and <i>Artist</i> fields with a tag editor. ID3v2.3 with "
            "UTF-16 or ISO-8859-1 text is the most compatible choice; most editors use it by default."),
          box("The tags are only read for display and ordering. The game plays the file the same way with or "
              "without them.", "note")]

    # 8
    s += [P("8. The station logo", h1),
          P("The dialog shows the logo of the station that is playing, in a 96 × 96 pixel frame. The plugin looks "
            "for it in the station folder in this order:")]
    s += steps([C("logo.png") + ".",
                "Otherwise the first image file it finds: " + C(".png") + ", " + C(".jpg") + ", " + C(".jpeg") +
                ", " + C(".bmp") + " or " + C(".gif") + ". An album cover " + C("cover.jpg") + " works.",
                "For the game's own stations, the same search in their " + C("Music") + " subfolder ("
                + C("Radio\\Stations\\Mayor\\Music\\") + ", " + C("Radio\\Stations\\Region\\Music\\") + ").",
                "For the game's Region and Mayor stations, shown as <b>Genesis Wave FM</b> and <b>City Hall "
                "FM</b>, the logos built into the plugin (" + C("GameStationNames=false") + " in the INI keeps "
                "the names Region and Mayor).",
                "Otherwise the plugin draws a logo with the station's initials."])
    s += [P("Making a good logo", h2)]
    s += bullets(["Use a <b>square</b> image. Any size works, because the image is scaled to fit 96 × 96 keeping "
                  "its proportions. A 96 × 96 image is shown pixel for pixel, the sharpest result; larger images "
                  "(256 × 256, 512 × 512) are scaled down smoothly.",
                  "A non-square image is centred, and the empty space is filled with the dialog's light background "
                  "colour (RGB 237, 243, 240).",
                  "PNG transparency is blended over the same background colour.",
                  "Keep text large and simple: the logo is small on screen.",
                  "If the folder contains several images, name the one you want " + C("logo.png") + " so the "
                  "choice does not depend on file names."])

    # 9
    s += [CondPageBreak(70 * mm), P("9. Optional: DJ, jingles and commercials", h1),
          P("The game's stations can mix short clips between the songs. A custom station can have the same "
            "optional subfolders, which work the same way as in the game's own stations:"),
          table([["Subfolder", "Content"],
                 [C("DJ\\"), "Short spoken announcements."],
                 [C("Jingle\\"), "Station identifications and short musical stings."],
                 [C("Commercials\\"), "Advertisements, real or invented."]], [40, 126]),
          P("Put the audio files directly in each subfolder, with the same formats as the songs. If a subfolder is "
            "missing or empty, the station plays only music. The song order of chapter 6 also applies inside each "
            "subfolder."),
          P("How often they play", h2),
          P("Between songs the station decides at random whether to play a clip: a DJ announcement with a 50 % "
            "chance when its turn comes, a jingle or a commercial with 10 %. Change these values in "
            + C("SC4RadioStation.ini") + " with " + C("DJChance") + ", " + C("JingleChance") + " and "
            + C("CommercialChance") + " (0 = never, 100 = every time, " + C("default") + " = the game's value). "
            "Before a clip's turn comes, the station often plays more songs in a row: " + C("MusicChance") + " "
            "(75 % in the game) is the chance of one more song, so lower it to hear clips more often. "
            "These values apply to every station."),
          P("Each station has its own commercials", h2),
          P("A station plays only its own commercials, like its DJ announcements and jingles: the plugin points "
            "every custom station at its own " + C("Commercials") + " folder (the game itself would read one folder "
            "for all the custom stations)."),
          P("Entering a city or going back to the region stops the song that is playing; the station then moves "
            "on to its next turn, so a DJ announcement or a commercial can follow a song that was cut short. This "
            "is the game's behaviour."),
          box("Keep clips short (5 to 30 seconds) and at the same loudness as the songs, so that they do not "
              "interrupt the music too much.", "tip")]

    # 10
    s += [P("10. Testing the station in game", h1)]
    s += steps(["Start SimCity 4 and open a region or a city.",
                "Click the <b>radio button</b> in the top-right corner of the game window (or type " + C("Radio") +
                " in the cheat box, Ctrl+X).",
                "Choose your station in the list. The logo, the \"Now playing\" line and the song line change at once.",
                "Click <b>Skip Song</b> a few times to check the order of the songs.",
                "Click <b>Accept</b> to keep the station. It stays locked in the region view and in every city, and "
                "it is remembered at the next start."])
    s += [P("Reading the log", h2),
          P("At each start the plugin writes " + C("SC4RadioStation.log") + " next to the DLL. For a working "
            "station you should find lines like these:", lead),
          codeblock("Custom stations in C:\\Users\\...\\Plugins\\085-radio-stations\\: 1 found, 1 loaded\n"
                    "Station 3: 'Jazz FM' (id j4zf)\n"
                    "Song order: track"),
          P("Station controls", h2),
          table([["Control / command", "Effect"],
                 ["Station list", "Locks a station, or <i>Automatic</i> for the game's behaviour."],
                 ["&lt; Station / Station &gt;", "Previous / next station. The song is chosen by the new station."],
                 ["Skip Song", "Next song of the current station."],
                 [C("Radio Jazz FM"), "Locks a station from the cheat box (name, number or 4-character code)."],
                 [C("RadioNext") + ", " + C("RadioPrev") + ", " + C("RadioSkip"), "The same as the buttons."],
                 [C("Radio auto"), "Back to the game's Region / Mayor music."]], [58, 108])]
    s += [P("Testing the clips quickly", h2),
          P("Waiting for a clip's turn can take several songs. Set " + C("DebugCheats=true") + " in "
            + C("SC4RadioStation.ini") + " (it is off by default) and restart the game: two extra commands become "
            "available in the cheat box."),
          table([["Command", "Effect"],
                 [C("RadioClip DJ") + "<br/>" + C("RadioClip Jingle") + "<br/>" + C("RadioClip Commercial"),
                  "Plays a clip of the current station at once, in place of what is playing; the station then goes "
                  "on with its songs."],
                 [C("RadioInfo"), "Shows the current station, the song, how many songs, DJ clips, jingles and "
                  "commercials the station has, the song gap and the chances. Also written to the log."]], [58, 108]),
          P("The log also lists the clips of each station when the radio starts:", lead),
          codeblock("Station 'auto' lists: 12 songs, 1 DJ, 0 jingles, 1 commercials\n"
                    "Debug: RadioClip commercial"),
          box("To shorten the wait without the cheats, lower " + C("MusicChance") + " and raise " + C("DJChance") +
              ", " + C("JingleChance") + " and " + C("CommercialChance") + " (100 = every time). Put "
              + C("DebugCheats") + " back to " + C("false") + " when you have finished testing.", "tip")]

    # 11
    s += [CondPageBreak(70 * mm), P("11. Sharing a station", h1),
          P("To share a station, zip it <b>together with the " + C("085-radio-stations") + " folder</b>, so that "
            "whoever receives it only has to extract the archive into their Plugins folder:", lead),
          codeblock("Jazz_FM.zip\n"
                    "└── 085-radio-stations\\\n"
                    "    └── Jazz FM\\\n"
                    "        ├── logo.png\n"
                    "        ├── 01 - Morning Blue.mp3\n"
                    "        └── ..."),
          P("Before publishing", h2)]
    s += bullets(["Delete the hidden " + C(".id") + " file from the copy you zip (show hidden files in Explorer). "
                  "Each player's plugin creates its own and avoids clashes with their other stations.",
                  "Check that every file plays and that the tags are filled in.",
                  "Include a short " + C("README.txt") + " with the station name, the track list, the author and "
                  "the licence of the music.",
                  "Make sure you have the right to distribute every file (see chapter 4)."])
    s += [P("Installing a shared station", h2),
          P("Extract the archive into " + C("Documents\\SimCity 4\\Plugins") + " so that the station ends up in "
            + C("Plugins\\085-radio-stations\\<Station>\\") + ", then restart the game. Nothing else needs to be "
            "configured.")]

    # 12
    s += [CondPageBreak(70 * mm), P("12. Station packs: one file for a whole station", h1),
          P("Instead of loose MP3 files, a station can keep all its songs, and its logo, in <b>one file</b> with the "
            "extension " + C(".sc4radio") + ". The folder structure does not change: the pack goes in the station "
            "folder, and the folder name is still the station name."),
          codeblock("Documents\\SimCity 4\\Plugins\\085-radio-stations\\\n"
                    "└── Jazz FM\\\n"
                    "    └── Jazz FM.sc4radio"),
          box("Station packs are new in version 1.1.0 and hold MP3 songs only.", "note"),
          P("Creating a pack", h2)]
    s += steps(["Prepare the station folder as usual (chapters 3 to 8): the MP3 files with their tags, and a logo.",
                "Install Python 3, then run the script " + C("make_station_dat.py") + ", included in the plugin's download:",
                ])
    s += [codeblock('python make_station_dat.py "C:\\Music\\Jazz FM"'),
          P("The script reads the MP3 files directly in the folder and the logo (" + C("logo.png") + ", or the first "
            "image), and the clips in its " + C("DJ") + ", " + C("Jingle") + " and " + C("Commercials") + " subfolders (chapter 9), and writes " + C("dist\\085-radio-stations\\Jazz FM\\Jazz FM.sc4radio") + ". Zip the "
            + C("085-radio-stations") + " folder to share the station, as in chapter 11."),
          P("How it works", h2)]
    s += bullets(["Nothing is extracted or copied: the songs play straight from the pack.",
                  "At startup the plugin writes a hidden playlist, " + C("_sc4radio-station.m3u") + ", in the station "
                  "folder, next to the hidden " + C(".id") + " file, and updates it when the pack changes. Do not "
                  "edit it, and do not include it in a shared station. DJ, jingles and commercials get the same playlist in hidden folders inside " + C("DJ") + ", " + C("Jingle") + " and " + C("Commercials") + " (the game adds a language folder to each), created only when the pack has such clips.",
                  "Song order, titles and artists come from the ID3 tags inside the MP3 files, exactly as in chapters "
                  "6 and 7.",
                  "Put the loose MP3 files away once the pack is made: songs found both loose and in the pack would "
                  "play twice.",
                  "A " + C(".dat") + " file with songs in a station folder works too; " + C(".sc4radio") + " makes it "
                  "clear what the file is.",
                  "The pack also stores the station name, used when sc4pac installs it (below)."])
    s += [P("Sharing a station through sc4pac", h2),
          P("sc4pac, the SimCity 4 package manager, installs each package into its own folder, such as "
            + C("Plugins\\150-mods\\your-name.radio-jazz-fm.1.0.0.sc4pac\\") + ", and ships only DBPF files: a "
            "station for sc4pac is therefore one " + C(".sc4radio") + " pack, with its DJ announcements, jingles and "
            "commercials inside. The plugin finds the packs in these folders and names the stations after the name "
            "stored in the pack, so the name stays the same when the package is updated."),
          P("In the package's metadata, include the pack and depend on the plugin:", lead),
          codeblock("subfolder: 150-mods\n"
                    "dependencies:\n"
                    "  - ulisse-wolf:sc4-radio-station\n"
                    "assets:\n"
                    "  - assetId: your-name-radio-jazz-fm\n"
                    "    include:\n"
                    '      - "/Jazz FM\\\\.sc4radio$"'),
          box("A station installed by hand in " + C("085-radio-stations") + " wins over an sc4pac station with the "
              "same name.", "note")]

    # 13
    s += [P("13. Troubleshooting", h1),
          table([["Problem", "Cause and solution"],
                 ["The station is not in the list.",
                  "Check that it is in " + C("Plugins\\085-radio-stations\\<Station>\\") + " with the audio files "
                  "directly inside, and restart the game. The log line <i>Custom stations in ...</i> shows how many "
                  "were found."],
                 ["Log: <i>Folder '...' has no audio files: ignored</i>.",
                  "The folder has no " + C(".mp3") + ", " + C(".wav") + ", " + C(".xa") + ", " + C(".m3u") + " or "
                  + C(".pls") + " file directly inside it. Move the files up from any subfolder."],
                 ["Log: <i>move the audio files from Music\\ up into the station folder</i>.",
                  "The songs are in a " + C("Music\\") + " subfolder. Move them into the station folder."],
                 ["Log: <i>cannot write ... .id</i>.",
                  "The plugin could not create the hidden code file. Check that the folder is not read-only and "
                  "not inside a protected location."],
                 ["The songs play in the wrong order.",
                  "Check the <i>Track</i> tags first (they win over file names), then the numbers at the start of "
                  "the names, and that " + C("SongOrder") + " is " + C("track") + " in the INI (log: <i>Song "
                  "order: track</i>)."],
                 ["The song line shows the file name.",
                  "The file has no Title tag. Fill it with a tag editor."],
                 ["The logo is missing or wrong.",
                  "Name the image " + C("logo.png") + " and make sure it is a real PNG/JPEG file (not a renamed "
                  "WebP or HEIC)."],
                 ["A file does not play or stops.",
                  "Convert it to MP3, 44.1 kHz, CBR (chapter 4)."],
                 ["DJ clips, jingles or commercials never play.",
                  "Check the log line <i>Station '...' lists: ...</i> for the number of clips, raise the chances "
                  "(chapter 9) or test at once with " + C("RadioClip") + " (chapter 10)."],
                 ["A station installed with sc4pac is missing.",
                  "The log lists <i>Station '...' from sc4pac</i> for each pack found; a station with the same name "
                  "in " + C("085-radio-stations") + " wins (chapter 12)."],
                 ["No music at all.",
                  "Turn the music on in the dialog or in the game's Audio Options and raise the music volume."],
                 ["Accents in names look wrong.",
                  "Use characters from your Windows language only, or plain letters."]], [52, 114])]

    # 13
    s += [PageBreak(), P("14. Checklist", h1),
          P("Use this list before playing or sharing a new station.")]
    check = [["", "Item"],
             ["☐", "The station is a folder in " + C("Documents\\SimCity 4\\Plugins\\085-radio-stations\\") + "."],
             ["☐", "The folder name is the station name you want to see in game."],
             ["☐", "The audio files are directly in the station folder (not in " + C("Music\\") + ")."],
             ["☐", "Files are MP3, 44.1 kHz, constant bit rate (or WAV / XA)."],
             ["☐", "Title and Artist tags are filled in."],
             ["☐", "The order is set by Track tags or by numbers at the start of the file names."],
             ["☐", "A square " + C("logo.png") + " is in the station folder (optional)."],
             ["☐", "Optional " + C("DJ\\") + ", " + C("Jingle\\") + ", " + C("Commercials\\") + " subfolders contain "
                   "short clips."],
             ["☐", "The game was restarted, and the log lists the station."],
             ["☐", "The station plays in the dialog, and Skip Song follows the expected order."],
             ["☐", "For sharing: zipped with the " + C("085-radio-stations") + " folder, hidden " + C(".id") +
                   " file removed, licence of the music checked."]]
    data = [[P(a, ParagraphStyle("ck", parent=cell, fontSize=12, alignment=TA_CENTER)), P(b, cell)] for a, b in check[1:]]
    t = Table(data, colWidths=[12 * mm, 154 * mm])
    t.setStyle(TableStyle([("ROWBACKGROUNDS", (0, 0), (-1, -1), [colors.white, PANEL]),
                           ("BOX", (0, 0), (-1, -1), .6, LINE), ("INNERGRID", (0, 0), (-1, -1), .4, LINE),
                           ("VALIGN", (0, 0), (-1, -1), "MIDDLE"), ("TOPPADDING", (0, 0), (-1, -1), 6),
                           ("BOTTOMPADDING", (0, 0), (-1, -1), 7)]))
    s += [t, Spacer(1, 14),
          P("SC4Radio-Station is free software under the GNU LGPL 2.1. Source code, releases and bug reports: "
            "github.com/UlisseWolf/SC4Radio-Station. SimCity 4 is a trademark of Electronic Arts Inc.; this "
            "plugin is not affiliated with or endorsed by Electronic Arts.", small)]

    # Keep each introductory paragraph on the same page as the block it introduces.
    merged = []
    for f in s:
        if isinstance(f, KeepTogether):
            while merged and isinstance(merged[-1], Paragraph) and merged[-1].style.name in ("lead", "h2", "h1"):
                f = KeepTogether([merged.pop()] + list(f._content))
        merged.append(f)
    s = merged

    doc = Doc(out)
    doc.multiBuild(s)


if __name__ == "__main__":
    build(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
