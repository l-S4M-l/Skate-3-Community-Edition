"""The launcher's line icons, one set drawn alike (24 x 24, 2 wide), in any colour and crisp at any scale."""
from __future__ import annotations

from functools import lru_cache

from PyQt5.QtCore import QByteArray, QRectF, Qt
from PyQt5.QtGui import QIcon, QPainter, QPixmap
from PyQt5.QtSvg import QSvgRenderer

TEXT, DIM, OFF, ORANGE, INK = "#f4f5f6", "#a6b0b6", "#747f86", "#ff7400", "#160900"
PATHS = {
    "home": "M4 11l8-7 8 7v9h-5.5v-6h-5v6H4z", "mods": "M4 4h7v7H4zM13 13h7v7h-7zM4 13h7v7H4zM16.5 3.5v7M13 7h7",
    "profiles": "M12 4a4 4 0 1 0 0 8a4 4 0 1 0 0-8M4 20.5c.8-4 4-6 8-6s7.2 2 8 6",
    "settings": "M4 7h9M18 7h2M4 17h2M11 17h9M15.5 4.8a2.2 2.2 0 1 0 0 4.4a2.2 2.2 0 1 0 0-4.4M8.5 14.8a2.2 2.2 0 1 0 0 4.4a2.2 2.2 0 1 0 0-4.4",
    "controllers": "M7.500 7h9a5 5 0 0 1 4.900 4l.9 4.600a2.600 2.600 0 0 1-4.700 2L15.800 15H8.200l-1.800 2.600a2.600 2.600 0 0 1-4.700-2l.9-4.600a5 5 0 0 1 4.900-4zM8 9.500v3M6.500 11h3M15.500 10h.01M17.500 12h.01",
    "builder": "M14.500 4.500l5 5L9 20H4v-5zM12 7l5 5", "export": "M12 3v11M7.500 9.800L12 14.300l4.500-4.500M4 16v4.500h16V16",
    "import": "M12 14.500v-11M7.500 8L12 3.500 16.500 8M4 16v4.500h16V16",
    "skaters": "M14 1.800a1.700 1.700 0 1 0 .01 0M12.800 7.500L10.300 11.500L15 13.500V17M10.300 11.500L7 13.500V17M6.500 7L12.800 7.500L17.500 9.500M2 15.200L4.200 17H19.800L22 15.200M6.500 20.500a1.200 1.200 0 1 0 .01 0M17.500 20.500a1.200 1.200 0 1 0 .01 0",
    "reel": "M3 5h18v14H3zM8 5v14M16 5v14M3 9.700h5M3 14.300h5M16 9.700h5M16 14.300h5", "folder": "M3 6.500h6l2 2.500h10v10.500H3z",
    "search": "M10.500 4a6.500 6.500 0 1 0 0 13a6.500 6.500 0 1 0 0-13M15.500 15.500L21 21", "plus": "M12 5v14M5 12h14",
    "trash": "M4 7h16M9.500 7V4h5v3M6 7l1 13.500h10L18 7M10 11v5.500M14 11v5.500", "close": "M6 6l12 12M18 6L6 18", "check": "M4.500 12.500l5 5 10-11",
    "warn": "M12 4L2.500 20.500h19zM12 10v5M12 17.800v.1", "refresh": "M20 12a8 8 0 1 1-2.500-5.800M20 3.500V8h-4.500", "copy": "M8.500 8.500H20V20H8.500zM15.500 8.500V4H4v11.500h4.500",
    "grid": "M4 4h6.500v6.500H4zM13.500 4H20v6.500h-6.500zM4 13.500h6.500V20H4zM13.500 13.500H20V20h-6.500z", "list": "M8.500 6H20M8.500 12H20M8.500 18H20M4 6h.01M4 12h.01M4 18h.01",
    "external": "M14 4h6v6M20 4l-9 9M18 14v6H4V6h6", "image": "M3.500 4.500h17v15h-17zM3.500 16l5-5 4 4 3-3 5 5M15.500 7.500a1.500 1.500 0 1 0 0 3a1.500 1.500 0 1 0 0-3",
    "heart": "M12 20S3.500 15 3.500 9.200A4.600 4.600 0 0 1 12 6.700a4.600 4.600 0 0 1 8.500 2.500C20.500 15 12 20 12 20z", "film": "M7 4.500v15l12.500-7.500z", "stop": "M6.500 6.500h11v11h-11z",
    "sun": "M12 8a4 4 0 1 0 0 8a4 4 0 1 0 0-8M12 2.500v2M12 19.500v2M2.500 12h2M19.500 12h2M5.300 5.300l1.400 1.400M17.300 17.300l1.400 1.400M18.700 5.300l-1.400 1.400M6.700 17.300l-1.400 1.400",
    "cloud": "M7 15.500a4 4 0 0 1 .3-8a5.300 5.300 0 0 1 10.200 1.300a3.400 3.400 0 0 1-.5 6.700zM8.500 18.500l-1 2.500M12.500 18.500l-1 2.500M16.500 18.500l-1 2.500",
    "tree": "M12 2.500L7 9h2.500L5.500 14.500H8.500L4 19.500h16l-4.500-5h3L14.500 9H17zM12 19.500v2.500", "letters": "M3 19L8.500 5L14 19M5 14.500h7M18.300 12.500a3 3.300 0 1 0 0 6.600a3 3.300 0 1 0 0-6.600M21.300 12.500V19",
    "flag": "M5 21.500V3.500M5 4.500h13.500l-3 4.500 3 4.500H5", "trophy": "M7.500 3.500h9v6a4.500 4.500 0 0 1-9 0zM7.500 5.500H4c0 3 1.200 4.700 3.700 5M16.500 5.500H20c0 3-1.200 4.700-3.700 5M12 14v4M8 20.500h8",
    "layout": "M3 4.500h18v15H3zM6.500 8h4M6.500 16h2.500M15.500 8h2M14 16h3.500", "map": "M3 6l6-2.500 6 2.500 6-2.500V18l-6 2.500-6-2.500-6 2.500zM9 3.500V18M15 6v14.500",
}
FILLED = {"play": "M7 4.500v15l12.500-7.500z"}


@lru_cache(maxsize=256)
def pixmap(name: str, colour: str = TEXT, size: int = 18, scale: float = 2.0) -> QPixmap:
    shape = (f'<path d="{FILLED[name]}" fill="{colour}"/>' if name in FILLED else
             f'<path d="{PATHS[name]}" fill="none" stroke="{colour}" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>')
    renderer = QSvgRenderer(QByteArray(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">{shape}</svg>'.encode()))
    picture = QPixmap(round(size * scale), round(size * scale))
    picture.fill(Qt.transparent)
    painter = QPainter(picture)
    renderer.render(painter, QRectF(picture.rect()))
    painter.end()
    picture.setDevicePixelRatio(scale)
    return picture


def icon(name: str, colour: str = TEXT, on: str | None = None, size: int = 18) -> QIcon:
    """`colour` at rest, `on` for a checked button, grey when it is disabled (on an orange button: as its words, main.qss)."""
    made = QIcon(pixmap(name, colour, size))
    made.addPixmap(pixmap(name, "#a06a3a" if colour == INK else OFF, size), QIcon.Disabled)
    if on:
        made.addPixmap(pixmap(name, on, size), QIcon.Normal, QIcon.On)
        made.addPixmap(pixmap(name, on, size), QIcon.Active, QIcon.On)
    return made
