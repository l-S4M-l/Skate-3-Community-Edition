"""A frame of a video, as File Explorer shows it: Windows' own thumbnails (ctypes only), which Windows also keeps on disk."""
from __future__ import annotations

import ctypes
import os
from ctypes import wintypes
from pathlib import Path

from PyQt5.QtCore import QSize
from PyQt5.QtGui import QImage


class _GUID(ctypes.Structure):
    _fields_ = [("a", wintypes.DWORD), ("b", wintypes.WORD), ("c", wintypes.WORD), ("d", ctypes.c_ubyte * 8)]


class _Bitmap(ctypes.Structure):  # BITMAP
    _fields_ = [("type", wintypes.LONG), ("width", wintypes.LONG), ("height", wintypes.LONG), ("stride", wintypes.LONG),
                ("planes", wintypes.WORD), ("depth", wintypes.WORD), ("bits", ctypes.c_void_p)]


class _Header(ctypes.Structure):  # BITMAPINFOHEADER
    _fields_ = [("size", wintypes.DWORD), ("width", wintypes.LONG), ("height", wintypes.LONG), ("planes", wintypes.WORD), ("depth", wintypes.WORD),
                ("compression", wintypes.DWORD), ("image", wintypes.DWORD), ("x", wintypes.LONG), ("y", wintypes.LONG), ("used", wintypes.DWORD),
                ("important", wintypes.DWORD)]


_FACTORY = _GUID(0xBCC18B79, 0xBA16, 0x442F, (ctypes.c_ubyte * 8)(0x80, 0xC4, 0x8A, 0x59, 0xC3, 0x0C, 0x46, 0x3B))  # IShellItemImageFactory
_THUMBNAIL_ONLY = 8  # SIIGBF_THUMBNAILONLY: an error, not the file type's icon, for a video without one


def video_frame(path: Path, size: QSize) -> QImage:
    """A frame of the video, at most `size`; a null picture when Windows has none (a broken file, no codec). Slow the first time: not for
    the window's own thread."""
    if os.name != "nt": return QImage()
    ole32, shell32 = ctypes.WinDLL("ole32"), ctypes.WinDLL("shell32")
    started = ole32.CoInitializeEx(None, 2) >= 0  # (apartment threaded: what thumbnail makers expect)
    try:
        item = ctypes.c_void_p()
        create = shell32.SHCreateItemFromParsingName
        create.argtypes = [wintypes.LPCWSTR, ctypes.c_void_p, ctypes.POINTER(_GUID), ctypes.POINTER(ctypes.c_void_p)]; create.restype = ctypes.HRESULT
        create(str(path), None, ctypes.byref(_FACTORY), ctypes.byref(item))
        try:
            bitmap = wintypes.HBITMAP()
            get_image = ctypes.WINFUNCTYPE(ctypes.HRESULT, wintypes.SIZE, ctypes.c_int, ctypes.POINTER(wintypes.HBITMAP))(3, "GetImage")
            get_image(item, wintypes.SIZE(size.width(), size.height()), _THUMBNAIL_ONLY, ctypes.byref(bitmap))
            return _picture(bitmap)
        finally:
            ctypes.WINFUNCTYPE(ctypes.c_ulong)(2, "Release")(item)
    except OSError:
        return QImage()
    finally:
        if started: ole32.CoUninitialize()


def _picture(bitmap: wintypes.HBITMAP) -> QImage:
    """The bitmap as a picture; the bitmap is freed."""
    gdi32, user32 = ctypes.WinDLL("gdi32"), ctypes.WinDLL("user32")
    gdi32.GetObjectW.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p]; gdi32.DeleteObject.argtypes = [wintypes.HANDLE]
    gdi32.GetDIBits.argtypes = [wintypes.HDC, wintypes.HBITMAP, wintypes.UINT, wintypes.UINT, ctypes.c_void_p, ctypes.c_void_p, wintypes.UINT]
    user32.GetDC.argtypes = [wintypes.HWND]; user32.GetDC.restype = wintypes.HDC; user32.ReleaseDC.argtypes = [wintypes.HWND, wintypes.HDC]
    screen = user32.GetDC(None)
    try:
        info = _Bitmap(); gdi32.GetObjectW(bitmap, ctypes.sizeof(info), ctypes.byref(info))
        picture = QImage(info.width, info.height, QImage.Format_RGB32)
        if picture.isNull(): return picture
        header = _Header(ctypes.sizeof(_Header), info.width, -info.height, 1, 32)  # (minus: from the top row down, as Qt has it)
        rows = gdi32.GetDIBits(screen, bitmap, 0, info.height, int(picture.bits()), ctypes.byref(header), 0)
        return picture if rows == info.height else QImage()
    finally:
        user32.ReleaseDC(None, screen); gdi32.DeleteObject(bitmap)
