# Buttons and menus catalog, with effects

Living document, by tomo, 2026-12-24. Reference for our own market game. Companion to [the framework](MARKET-SIM-FRAMEWORK-PLAYBOOK-AND-MECHANICS-2026-12-24.md). Descriptions are in our own words.

Marks: **USED** (tomo pressed it and saw the result), **SEEN** (the button was on screen, not pressed), **NOT OPENED** (nobody has looked inside). Every effect in the "others" column is an **ESTIMATE** unless it says observed.

## 1. Window menus

| Menu | Item | Mark | What it does | Effect on others (estimate) |
|---|---|---|---|---|
| File | New Game | USED | Asks computer players yes or no, player count 2 to 5, names, starting money, years, difficulty 1 to 4; builds a fresh company database | A new world |
| File | Open Saved Game | USED | Offers the last game, or a slot 1 to 50 | Replaces the current world |
| File | Restart | USED | Drops the current game without saving | None |
| File | Save, Save As | SEEN | Writes a slot | None |
| File | Exit | SEEN | Quits | None |
| Game Options | High score, customizer, updates, forum, tutorial, manual, sister game | SEEN | Help and extras | None |
| Settings | Ticker speed | SEEN | How fast time runs | Rivals and news move at the same pace |
| Settings | Currency | SEEN | Money shown; chosen before a new game | None |
| Settings | Cheat mode | SEEN | On or off | Could distort scores |
| Settings | Law firm | SEEN | Picks a firm | Probably lawsuit odds and fees |
| Settings | Suppress popups, suppress earnings reports | SEEN | Fewer interruptions | None |
| Settings | Autosave | SEEN | On or off | Can overwrite a slot |
| Settings | Exercise options, make or take physical delivery | SEEN | How contracts settle | Settles with the other side |
| Settings | Sweep cash to repay loan | SEEN | Spare cash pays debt | None |
| Settings | Chart size, auto add to stream list | SEEN | Display | None |
| Settings | Autopilot | SEEN | The game manages some things itself | Acts on your companies |
| Help | Help, registration, about | SEEN | Information | None |

## 2. Main desk

| Button | Mark | What it does | Effect on others (estimate) |
|---|---|---|---|
| Stock symbol and Go | USED | Makes a company the active one; industry and watch list follow | None |
| Industry list | SEEN | Picks an industry | None |
| Select player, Select corp, Select last | USED player | Changes who you act as | None |
| My news | SEEN | News about you | None |
| Entity info | SEEN | Opens the research menu for the active entity | None |
| General | USED | Market-wide research menu (section 4) | None |
| Buy stock | USED | Section 6 | Price rises with your buying (stated by the game) |
| Sell stock | USED | Portfolio list, pick, percent, tax warning, confirm | Your selling likely lowers the price |
| Buy / Sell | USED | Section 7 | Varies |
| Financing | USED | Section 8 | Varies |
| Management | SEEN | Section 9 | Varies |
| Other trans | SEEN as a company | Section 11 | Aimed at others |
| Misc menu | SEEN as a company | Section 12 | Mixed |
| End turn | USED | Computer players act; ticker stops | Observed: a rival founded a holding company and became its chief |
| Chart | SEEN | Price chart of the active company | None |
| Cheat | SEEN, never to be used | Adds or removes cash, or sells inside tips. jb never cheats and does not want it | Would break fair play; leave it out of our game |
| Ticker on/off | USED | Runs or stops time | Everyone moves while it runs |
| Watch list: add/delete, select, fill, clear | SEEN | Manages the list | None |
| Click on net worth, index, rates, commodities | USED net worth | Five-year chart | None |

## 3. Quick search buttons

| Button | Mark | Shows |
|---|---|---|
| Research report | SEEN | Summary of the active company |
| Financial profile | USED | Balance sheet, book value and price per share, past earnings, ratios |
| Earnings report | SEEN | Earnings |
| List portfolio holdings | USED | Stakes held, percent, price, dividend, value |
| List put and call options | SEEN | Option positions |
| List futures contracts | SEEN | Futures positions |
| List shareholders | USED | Owners, public share, who controls |
| My corporations | USED | Companies you control with earnings and ratings; click one to select |
| Recall database search list | SEEN | Last search results |

None of these change anything.

## 4. General research menu (USED)

All SEEN except database search (USED): market share, industrial growth rates, industry projection, industry summary, economic statistics, interest rates, view news, who is ahead, most cash, largest tax losses, largest market cap, database search, who owns what. Also player, select corp, close. Research only.

Database search filters (each a tick box with a limit): return on equity, price to earnings, price as percent of net worth, dividend yield, market value range, earnings next quarter, earnings past years, management rating, credit rating, analyst rating, industry demand improving, hide non-traded, has bonds. Clear, help, display results, close. More than 1,000 matches are refused.

## 5. Entity research menu (SEEN)

Research report, financial profile, earnings report, list shareholders, list portfolio, diagram of holdings, credit info, industry summary, industry projection, tax basis, list options, list futures, physical commodities, player, select corp, close.

## 6. Buying stock (USED)

Symbol box, then "from a holder or the market" when relevant, then a public offer rule notice past 5 percent, then percent to buy, then a borrow question if cash is short, then a final confirm with the average price.

Effects: price up (stated); debt and lower credit rating if borrowing (stated); past 5 percent you must offer to all holders (stated); a large stake can take control from the current owner (estimate).

## 7. Buy / Sell menu

| Button | Mark | Effect on others (estimate) |
|---|---|---|
| Buy stock | SEEN | As section 6 |
| Sell stock short | SEEN | Pressure down on the price; a loss if it rises |
| Buy, sell corporate bonds | SEEN | Lends to, or stops lending to, that company |
| Trade government bonds | USED | Long or short bond, buy or sell, by face amount; price follows rates |
| Buy, sell call options | SEEN | Needs someone on the other side |
| Buy, sell put options | SEEN | Needs someone on the other side |
| Trade futures | SEEN | Needs a counterparty; jb says large sizes may find none |
| Trade commodities | SEEN | Large trades may move the spot price |
| Player, my corps, close | SEEN | Change actor or leave |

## 8. Financing menu

| Button | Mark | What it does | Effect on others (estimate) |
|---|---|---|---|
| Start up new corp | USED | Industry, capital, name, country; you own all of it | A new competitor in that industry |
| Capital contribution | SEEN | Puts more money into a company | Raises that company's equity |

The menu shows more when you act through a company you control. Those buttons are NOT OPENED (jb's loop needs them: loans, share offers including private).

## 9. Management menu (SEEN, as a person)

Elect me as chief executive, resign, player, my corps, close. More is likely when a company is active: NOT OPENED.

## 10. Company menus: Financing and Management (SEEN, acting as your own company)

Financing:

| Button | What it appears to do | Effect on others (estimate) |
|---|---|---|
| Start up new corp | A subsidiary | New competitor |
| Capital contribution | Money into a wholly owned subsidiary (stated) | None outside |
| Public stock offering | Sell new shares to the public | Dilutes holders; price may fall; company gets cash |
| Private stock offering | Sell new shares to chosen buyers | Buyer gains a stake; dilutes holders. jb's flip step |
| Issue bonds | Borrow from investors | Debt and rating; buyers become lenders |
| Buy back or call bonds | Retire debt | Bondholders paid off |
| Extraordinary dividend | Take cash out to the owners (stated) | Company weaker, owners richer |
| Tax-free liquidation, taxable liquidation | Close the company into the parent | Company disappears; minority holders paid (guess) |
| Spin-off subsidiary | Hand a subsidiary's stock to holders (stated: spinning off) | Holders get a new company directly |

Management:

| Button | What it appears to do | Effect on others (estimate) |
|---|---|---|
| Elect me as chief executive, resign | You run it, for pay (stated: well paid) | Pay comes out of the company |
| Change managers | Replace management | Management rating and earnings move |
| Set dividend payout | Share of earnings paid out | Holders get income; less left to grow |
| Set productivity spending | Spend on efficiency | Lower earnings now, maybe higher later |
| Set growth rate | Target growth | More spending; industry rivals feel it |
| Restructure | Reorganize | One-off cost, then better or worse earnings |
| Antitrust suit | Sue a rival over competition | Rival pays or sheds assets |
| Autopilot on or off | The game manages it | Decisions made for you |

The menu changes with the company's industry (stated by the game).

## 11. Other transactions (SEEN, as a company)

| Button | What it appears to do | Effect on others (estimate) |
|---|---|---|
| Harassing lawsuit | Sue a rival's company without real grounds (stated) | Costs and distracts the target |
| Spread rumors | False rumors to push a stock down (stated) | Target price falls |
| Exercise call, exercise put | Use an option | The other side must deliver or buy |
| Change bank | Move to another bank (stated) | One bank loses a borrower, another gains |
| Decrease or increase company earnings | Shift reported earnings | Price follows; possible legal risk (guess) |
| Interest rate swaps | Trade fixed against floating interest | Needs a counterparty |
| For sale items | Things others are offering | Buying moves assets between companies |

The first two are dirty tactics. PROPOSED: decide with jb whether our game has them at all.

## 12. Misc menu (SEEN, as a company)

| Button | What it appears to do | Effect on others (estimate) |
|---|---|---|
| Borrow money, repay loan | Bank loan, or loan from an opposing player (stated) | Lender earns or is repaid |
| Stock split, reverse split | More or fewer shares, same value | None in value |
| Name change | Rename | None |
| Offer to sell stock | Offer held stock to buyers, slightly under market (stated) | A buyer gains a stake |
| Offer to sell assets | Offer business assets | A buyer in the industry grows |

## 13. Still to open

Cheat stays unused. To open: the person's versions of Management, Other transactions and Misc menu; what each button asks once pressed; research pages; short selling, options, futures, commodities.
