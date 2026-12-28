# Game UI Font Plan

The launcher may share navigation mechanics across games, but each game's title
screen and in-game UI should use its own theme, layout, and type system. These
font assets are bundled open fonts; they do not copy Bethesda's proprietary
font files or reproduce their exact glyph designs.

| Game family | Display / heading | Body / item text | Terminal / diagnostic text |
| --- | --- | --- | --- |
| Morrowind | Existing OpenMW MysticCards | Existing OpenMW DejaVu Sans | Existing DejaVu LGC Sans Mono |
| Oblivion | Cinzel Decorative | IM Fell English; DejaVu fallback for dense lists | DejaVu LGC Sans Mono |
| Fallout 3 / New Vegas | Oxanium | Share Tech Mono | Share Tech Mono |
| Fallout 4 / 76 | Oxanium | IBM Plex Sans | Share Tech Mono for Pip-Boy / terminal screens |

These are starting font pairings, not a claim that the per-game UI themes have
been implemented. Keep the existing Morrowind theme intact. Build separate
TES4, Fallout 3/New Vegas, and Fallout 4/76 theme resources and scene styles
before applying these fonts to game-specific menus. Do not let the Fallout
terminal face become the default font for the whole application.

## Bundled font sources and licenses

- **Cinzel Decorative** by Natanael Gama, SIL Open Font License 1.1. Bundled
  regular and bold files are in `fonts/tes4/`; license is
  `fonts/tes4/OFL-CinzelDecorative.txt`.
  Source: [Google Fonts](https://github.com/google/fonts/tree/main/ofl/cinzeldecorative).
- **IM Fell English** by Igino Marini, SIL Open Font License 1.1. The bundled
  Roman file and license are in `fonts/tes4/`.
  Source: [Google Fonts](https://github.com/google/fonts/tree/main/ofl/imfellenglish).
- **Share Tech Mono** by Carrois Type Design / Ralph du Carrois, SIL Open Font
  License 1.1. Source and license are in `fonts/fallout/`.
  Source: [Google Fonts](https://github.com/google/fonts/tree/main/ofl/sharetechmono).
- **Oxanium** by Severin Meyer, SIL Open Font License 1.1. The variable font
  and license are in `fonts/fallout/`.
  Source: [Google Fonts](https://github.com/google/fonts/tree/main/ofl/oxanium).
- **IBM Plex Sans** by IBM, SIL Open Font License 1.1. The variable font and
  license are in `fonts/fallout/`.
  Source: [Google Fonts](https://github.com/google/fonts/tree/main/ofl/ibmplexsans).

Each font's matching license text is included beside the relevant files. The
OpenMW fonts already bundled for Morrowind retain their existing attribution
and license files; they are only reused as Morrowind assets.
