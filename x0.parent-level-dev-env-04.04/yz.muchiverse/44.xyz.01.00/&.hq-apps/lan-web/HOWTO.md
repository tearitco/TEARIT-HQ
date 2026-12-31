# Our home web server: how to start it, open it, stop it

All commands run from the house folder `44.xyz.01.00`, after `lan_web.patch` is applied.

## Build (once; needs gcc and the OpenSSL headers)

    gcc -std=gnu11 -O2 -Wall -Wextra -o '&.hq-apps/lan-web/ops/+x/lan_web_op.+x' '&.hq-apps/lan-web/ops/lan_web_op.c' -lcrypto

If `ops/+x` is not there yet: `mkdir -p '&.hq-apps/lan-web/ops/+x'`.

## Start for the home network

Find this machine's home address:

    hostname -I

Use the one that starts with `192.168.`, `10.` or `172.16.` to `172.31.` (on the jb machine today it was `10.0.0.187`; a router can change it). Then:

    '&.hq-apps/lan-web/ops/+x/lan_web_op.+x' '&.hq-apps/lan-web/site' 10.0.0.187 8642 --log /tmp/lan_web.log

It prints `serving ... at http://10.0.0.187:8642/`.

**Another machine on the home network opens:** `http://10.0.0.187:8642/`

Use the number, exactly as printed. A machine name such as `jb.local` is refused on purpose.

## Only this machine (the default)

    '&.hq-apps/lan-web/ops/+x/lan_web_op.+x' '&.hq-apps/lan-web/site'

Then open `http://127.0.0.1:8642/`.

## Stop

Press **Ctrl+C** in its terminal. To have it stop by itself, add `--for 3600` (seconds). Nothing starts it again and nothing runs at boot.

## In the live room

- Type a name and press Enter (or Join). Your browser remembers it.
- Type a message and press Enter.
- In OUR browser, new lines are held back while a text box has the cursor. Press **Esc** to see them.
- The last 20 lines stay until the server stops. Nothing anyone types is written to disk.

## Good to know

- Anyone on your home network, guests on the Wi-Fi too, can read the pages and join the room under any name. There is no password and no encryption.
- To add a page, put it in `&.hq-apps/lan-web/site`. Served types: html, css, js, txt, png, jpg, gif, svg, ico, up to 2 MB each.
- If another machine cannot open it, a firewall may be in the way. I did not touch or check any firewall or router.
