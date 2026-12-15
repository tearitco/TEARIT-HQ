**Play it in your browser: https://jbmblockroachezinc.github.io/mothra-base/**

# Mothra Base (web, experimental)
A small base on the sea in your browser: make a clone, walk the base, take a mission, recover a car, read the vehicle stats. Static files (GitHub Pages), no server, no cash. **This is a game: tears and everything in it are game values with no cash value and no cash exchange, ever.**

- `docs/index.html` start screen (the six options of `options.pdl`), `docs/play.html` the base (a live vector canvas of the TRUE geometry rows, a turning helicopter rotor, menus as pages), `docs/help.html`.
- `docs/game.js` is ONE pure ES5 file: the ledger (hash chained), the walking rule, missions, vehicles, pages and the key driver. It mirrors the house C ops and is graded against them: the same key relay goes through the C driver and through this file and the two ledgers must be byte for byte identical (harness case `web_mothra`).
- `docs/data/` are the house's own `.pdl` / hotspot / map files, published byte for byte (the same case compares them).
- Your game is a **ledger file**: rows, each linked to the one before. It is kept in this browser (localStorage) and you can download it; a damaged file is refused with the row where it breaks.
- Offline mode only in this version: no chain, no wallet, no key. Design for the chain and the token transfers: the house book `16.game/MOTHRA-BASE-WEB-VERSION-...-DESIGN-2026-12-13.md`.
- Run locally: serve `docs/` from any static web server (the page fetches `data/*`; it does not work from a `file://` address).
