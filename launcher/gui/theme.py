from __future__ import annotations

from pathlib import Path

from PyQt5.QtCore import QDir
from PyQt5.QtGui import QColor, QPalette
from PyQt5.QtWidgets import QApplication, QStyleFactory


def stylesheet(resources: Path) -> str:
    """assets/styles/main.qss, then each page's own rules (assets/styles/pages)."""
    styles = resources / "assets" / "styles"
    files = [styles / "main.qss", *sorted((styles / "pages").glob("*.qss"))]
    return "\n".join(f.read_text(encoding="utf-8") for f in files if f.is_file())


def configure_application_theme(app: QApplication, resources: Path) -> None:
    """Apply one dark palette and stylesheet to every application window."""
    QDir.addSearchPath("assets", str(resources / "assets"))
    fusion = QStyleFactory.create("Fusion")
    if fusion is not None:
        app.setStyle(fusion)

    palette = QPalette()
    colours = {
        QPalette.Window: "#121618",
        QPalette.WindowText: "#f4f5f6",
        QPalette.Base: "#1f262a",
        QPalette.AlternateBase: "#2a3237",
        QPalette.ToolTipBase: "#2a3237",
        QPalette.ToolTipText: "#f4f5f6",
        QPalette.Text: "#f4f5f6",
        QPalette.Button: "#2a3237",
        QPalette.ButtonText: "#f4f5f6",
        QPalette.BrightText: "#ffffff",
        QPalette.Link: "#ff8f33",
        QPalette.Highlight: "#ff7400",
        QPalette.HighlightedText: "#121618",
    }
    for role, colour in colours.items():
        palette.setColor(QPalette.All, role, QColor(colour))
    palette.setColor(QPalette.Disabled, QPalette.WindowText, QColor("#747f86"))
    palette.setColor(QPalette.Disabled, QPalette.Text, QColor("#747f86"))
    palette.setColor(QPalette.Disabled, QPalette.ButtonText, QColor("#747f86"))
    if hasattr(QPalette, "PlaceholderText"):
        palette.setColor(QPalette.All, QPalette.PlaceholderText, QColor("#8f999f"))
    app.setPalette(palette)

    if style := stylesheet(resources):
        app.setStyleSheet(style)
