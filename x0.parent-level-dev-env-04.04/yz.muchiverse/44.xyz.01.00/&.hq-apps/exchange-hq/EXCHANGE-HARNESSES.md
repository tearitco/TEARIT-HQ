# Exchange: named actions and harnesses

One command per action, on the real window, with real clicks and keys. Run from the house root (`44.xyz.01.00`).

## Once per machine
1. Build: `sh '&.hq-apps/exchange-hq/ops/build_exchange_manager.sh'` (also builds the chain programs and `xch_drive`; needs libX11-dev, libXtst, libssl-dev).
   Window program: `_.monads/_.livedesk-taskbar/ops/build_core_render.sh` if not built.
2. Screen: your own desktop, or a hidden one:
   `env -u DISPLAY -u WAYLAND_DISPLAY HOME=<empty folder> dbus-run-session -- gnome-shell --headless --wayland --no-x11 --wayland-display xch --virtual-monitor 1280x900 &`
   then `WAYLAND_DISPLAY=xch Xwayland :91 -nolisten tcp &` and use `DISPLAY=:91`.
3. Window: `sh '&.hq-apps/exchange-hq/open_exchange_hq.sh' "$PWD"`. Open only ONE window per package folder.

## Actions
`X='&.hq-apps/exchange-hq/ops/+x/xch_drive.+x'; DISPLAY=:91 "$X" "$PWD" <action> [words]`

| action | example | what the window does |
|---|---|---|
| signup / signin | `signup bob bpass` | makes or opens an account |
| signout | `signout` | |
| faucet | `faucet cones` | test coins into your wallet |
| deposit / withdraw | `deposit cones 5` | asks to confirm |
| buy / sell | `sell 2 0.055` | amount, price; asks to confirm |
| cancel | `cancel 3` | order number |
| lend | `lend mined 5 1 2 renew` | coin, amount, percent a day, days; asks to confirm |
| borrow | `borrow mined 1 2` | coin, amount, highest percent; asks to confirm |
| repay | `repay 3 all` | loan number; asks to confirm |
| unlend / unborrow | `unlend 1` | withdraw an open offer / request |
| ticket / stuck / say | `ticket lost`, `stuck 1`, `say 1 it is still missing` | help desk |
| confirm / back | `confirm` | answers the question |
| tab / read | `tab lend`, `read` | switch tab; print what is on screen |

It prints `says:` (the message line) and `asks:` (the question). Exit 2 = no window, 3 = that element is not on screen.

## Harness cases (`&.widgits/_shared-lib/harness/cases/`)
| case | proves | needs |
|---|---|---|
| `exchange_custody` (86 checks) | wallet and account as chain transfers, limits, locks, fill order, lending auction, escrow, repay, default, help desk, confirm step, four withdrawals at once, books balance | built ops |
| `exchange_drive` (8 checks) | the real window driven by name: create account, button, refusal, confirm, back, chain row | `XCH_DISPLAY=:91`, renderer built, no window open |
| `exchange_hq` (34 checks) | the old paper ledger (custody row removed) still behaves as before | built ops |

`books` is the check to run after any session: `exchange_manager.+x --once "$PWD" "$PWD/&.hq-apps/exchange-hq" "CMD:books actor=<name>"`.
