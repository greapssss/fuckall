# DEADZONE — development roadmap

This file is the canonical backlog. Update it whenever a feature is discussed, agreed, implemented, or verified. Keep statuses honest: a visual placeholder is not a finished gameplay system.

## Status legend
- **DONE** — implemented in the game code.
- **FOUNDATION** — code/data/rendering/input groundwork exists; the actual gameplay loop or editor still needs implementation.
- **PLANNED** — agreed direction or candidate feature; implementation has not started.
- **IDEA** — optional concept, not yet committed.

## Current foundations and unfinished systems

| Feature | Status | What exists | What remains |
|---|---|---|---|
| Cafe | FOUNDATION | Cafe building and interior, bunny barista, counter, pastry display, tables, selectable menu preview | Real ordering, payment/currency, stock, receiving items, sit/drink/eat interactions, resident visits |
| Pub | FOUNDATION | Separate pub building in the eastern/southern district, warm timber interior, bar counter, stools, bottle shelves and bear bartender | Drink menu, ordering/payment, regular patrons, resident conversations and evening social scenes |
| Town noticeboard | FOUNDATION | Physical board in town, three sample notices, selection and local pinned/accepted flags | Persistent task data, task objectives, completion conditions, rewards, resident-linked requests, refresh/schedule |
| Home decoration | FOUNDATION | Compact decoration records (type, position, yaw, scale), a few sample props, home decoration renderer | Furniture inventory/catalogue, placement mode, rotate/move/remove, collision/placement validation, save/load layout, item ownership |
| Player inventory | FOUNDATION | Backpack prop/animation, side-panel camera, selection of placeholder items | Real item data, stack sizes, pickup/drop/use/equip, save/load, links to shops/fishing/cooking |
| Shop browsing | FOUNDATION | Dedicated browse camera, 3x5 item grid, selection and placeholder objects | Real product catalogue, prices, buying/selling, stock, item transfer to inventory |
| Garden shop | FOUNDATION | Shop building/interior, raccoon seller, tools/seeds visual displays | Seed/tool item data, planting/gardening loop, purchases |
| Fish shop | FOUNDATION | Lakeside shop/interior, cat seller, fish and gear displays | Fishing activity, fish data, selling, collection/museum integration |
| Dialogue | FOUNDATION | NPC dialogue interactions and dialogue UI | Persistent relationship state, gifts, memory/quest flags, personality-specific schedules and dialogue |
| Adaptive resident simulation | FOUNDATION | Shared daily time blocks, resident-specific destination choices, road-waypoint movement, nearby-player focus and a separate pub destination | Improve obstacle-aware routing, richer context actions/reactions, persistence, and runtime tuning; verify that every resident can be followed for a full in-game day |
| Snow footpaths | DONE | Procedural compacted-snow paths connect homes, apartment blocks and shops | Optional visual polish after in-game review |
| Controller | DONE / VERIFY | XInput, left-stick movement, A interaction, B back/close, Y inventory, D-pad selection in supported panels | Physical-controller QA; right-stick camera and controller run mapping are not implemented |
| DZT1 textures | FOUNDATION | Texture editor/export format and C++ loader work has been added in earlier commits | Verify complete editor-to-game workflow and broaden material/texture use without PNG assets |
| Compact executable | DONE / VERIFY | Windows CI builds plain and UPX-packed EXEs; UPX integrity check runs | Runtime QA of both EXEs on target Windows machines; retain plain EXE as compatibility fallback |

## Agreed next gameplay systems

1. **Finish the noticeboard task loop.** Make each notice real data: title, description, objective, target, reward, status. Build one end-to-end task first (e.g. return a lost mitten to a resident), then generalize.
2. **Finish home decoration.** Add a small furniture catalogue and placement mode before adding lots of furniture. Persist placements. Reuse the existing decoration records and item data.
3. **Finish cafe ordering.** Connect menu entries to the item/currency/inventory systems. Start with one drink and one pastry, then add the rest. Let residents visit and sit later.
4. **Build one shared item/economy layer.** One item definition should be reused by inventory, shop stock, cafe menu, fishing, gifts, and storage. Avoid separate hardcoded item lists in each feature.
5. **Add save/load.** Persist inventory, currency, home layout, noticeboard tasks, relationships, and world progression in a compact versioned format.

## Candidate ideas (not yet committed)

- **Adaptive resident simulation (player-focused):** every resident has a lightweight daily schedule and a small set of believable points of interest while far from the player. When the player approaches or deliberately follows any resident, that resident is promoted to a higher-detail simulation: continuous walking between places, obstacle-aware navigation, context actions (stop, look, greet, work, rest), and persistent state. The goal is that any NPC can be followed and observed living a coherent day, without running expensive full simulation for the whole town at once. Use one shared behavior system, schedules and POI graph rather than bespoke scripts per resident. Keep transitions seamless: do not teleport or visibly pop NPCs when simulation detail changes. This is now a FOUNDATION: time-block schedules, destination selection, street waypoints and nearby-player focus are in code; natural navigation and full-day runtime QA remain.
- **Fishing at the frozen lake:** cast, wait, bite, reel, fish variety and seasonal availability; sell fish at the fish shop or donate to a collection.
- **Small town collection / museum:** fish, insects, fossils and keepsakes with a catalogue and display room. Gives exploration a gentle long-term goal.
- **Resident relationships:** gifts, preferences, birthdays, recurring routines, small personal requests and changing dialogue.
- **Cooking:** combine gathered ingredients into a few simple recipes; use the cafe/home kitchen as a social and domestic activity.
- **Community space restoration:** gradually repair or decorate one shared town building using found or earned materials.
- **Mail and lost-and-found:** letters, postcards, returned objects and small resident stories.
- **Seasonal town events:** winter market, lantern evening, snow sculpture day; low-pressure activities, not timed grind.
- **Visitors and bus stop:** occasional travellers, new shop stock, stories and small surprises.
- **Photo / keepsake journal:** let the player record favourite places, residents and moments.
- **Quiet activities:** sit with a warm drink, read, watch snowfall, listen to the radio, feed birds; small optional interactions that make resting feel like gameplay.
- **Resident hangout scenes:** neighbours occasionally meet at the cafe, lake or plaza; the player can join without triggering a formal quest.
- **Town radio / local bulletin:** short weather, visitor and event announcements that make the town feel alive and reuse the noticeboard's world-event data.
- **Personal comfort spaces:** let the player gradually make a favourite corner at home or in town, with small visual reactions rather than a score or grind.

## Design constraints

- The protagonist came to town to rest after burnout. Keep the game cozy and low-pressure: no punishing energy grind, stressful deadlines, or mandatory departure.
- The former employer's call is a later story turning point, not a forced countdown. Staying in town remains a valid outcome.
- Prefer reusable systems and compact procedural assets. Preserve visual quality and mechanics; do not shrink by degrading visuals.
- Do not add PNG files to the project. Game textures should use the compact custom formats already being developed.
- Do not mark a feature DONE just because a placeholder model, menu, or data structure exists.
- Do not expand scope without the user's approval. Implement one complete playable loop at a time.

## Suggested implementation order

1. Shared item definitions + save/load foundation.
2. One complete noticeboard task from posting to reward.
3. Real cafe order for one drink, connected to currency and inventory.
4. Home furniture placement + save/load.
5. Fishing as a complete activity, then connect it to fish shop and collection.
6. Resident gifts/relationships and daily routines.
7. Collection room, cooking, events and optional town expansions.

_Last updated: 2026-12-10. This roadmap is a living project document._
