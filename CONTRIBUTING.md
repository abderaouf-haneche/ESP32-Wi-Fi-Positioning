# Contributing

Thanks for taking a look. The firmware is one C file (`main/main.c`) with one web page
(`main/index.html`), built with ESP-IDF 6.0 for the ESP32-S3.

## Getting set up

```bash
git clone https://github.com/ozkanerbatuhan/ESP32-Wi-Fi-Positioning
cd ESP32-Wi-Fi-Positioning
idf.py set-target esp32s3
idf.py build
idf.py -p PORT flash monitor
```

The web page can be changed without a board: serve `main/index.html` from a small local server that
returns a fixed JSON answer for `/api/scan`.

## Picking something

- Issues labelled `good first issue` are small and say which file to open.
- `help wanted` issues are larger. If one says "write your plan here", please do that first, so
  nobody builds the wrong thing.
- Write a short comment on the issue before you start, so two people do not do the same work.
- One topic per pull request.

## House rules

- **Say what you tested with:** board, ESP-IDF version, and the number of access points around you.
- **Claims about accuracy need measurements:** real distances in metres next to the estimated ones.
- No names, addresses or MAC addresses of other people's networks in issues and screenshots.
- Shared data is protected by `s_lock`. Do not hold it while you send or scan.
- New code, comments and commits in English. The page text is Turkish for now.

## AI-assisted contributions

AI tools are welcome. Two conditions:

1. You have read and understood every line you submit, and you can explain it in review.
2. The pull request says which parts an AI tool wrote or changed, in one line.
