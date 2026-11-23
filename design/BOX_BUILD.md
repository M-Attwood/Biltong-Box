# Wooden box build (v6)

> **2026-11-16: not chosen.** The user is building the storage-tub box in [FINAL_BUILD.md](FINAL_BUILD.md). This file is kept for reference only.

**Date:** 2026-11-13. This is the box for the current electronics (see [SCHEMATIC.md](SCHEMATIC.md)). Where it differs from [FINAL_BUILD.md](FINAL_BUILD.md) (the plastic tub), this file wins.

**Regenerate everything:** `python design/box/box_drawings.py` (drawings, render page and [box/box_checks.txt](box/box_checks.txt) all come from the named dimensions at the top of that script).

## Drawings
| Sheet | What it shows |
|---|---|
| [BOX-01 assembly](box/BOX-01_assembly.svg) | Front view, section, top view, overall sizes, numbered parts list |
| [BOX-02 parts and cut list](box/BOX-02_parts_cutlist.svg) | How to cut the 3 panels; every panel with its holes and screws |
| [BOX-03 details](box/BOX-03_details.svg) | Load cell and rack, door seal + hinge + latch, vents and mesh, window, heater mount |
| [BOX-04 electronics and wires](box/BOX-04_electronics_wiring.svg) | Where each electronic part sits, cable routes, cut length of every wire |

**Render:** open [box/render.html](box/render.html) in a browser (drag to orbit; buttons for door, exploded view, meat).

![Door open](box/render_open.jpg)
![Closed](box/render_closed.jpg)
![Exploded](box/render_exploded.jpg)

## Decisions

**Size: 405 wide × 600 high × 444 deep outside** (369 × 564 × 405 inside, 84 L).
- 500 high would only take strips up to about 26 cm. Under the roof you need: load cell and spacers 24 + hook board 18 + hooks up to 70 + a 35 cm strip with stretch 370 + gap 20 + drip tray 63 = 565 mm.
- 600 is exactly half a 1200 mm panel, so it costs no extra timber and one cut per panel.
- The 405 × 405 footprint is the panel width, so there are no long cuts.

**Wood: 18 mm laminated radiata pine panel, 1200 × 405 mm (Bunnings Specrite), 3 panels.**
- Every part is 405 wide: only square crosscuts with a hand saw (about 6), no rip cuts except one short one for the hook board.
- 18 mm edges hold screws and hinge screws, and give a wide face for the door seal. The factory edges form that face, so your sawing accuracy doesn't affect the seal.
- Not plywood (thin edges, needs long cuts) and not MDF or chipboard (they swell).
- Seal it: water-based clear polyurethane, 2 coats outside and 3 inside, all edges. Let it cure at least 5 days before meat goes in.

**Door and seal.**
- A full-size door that closes *onto* the front edges (an overlay door). It is forgiving: nothing has to fit inside an opening.
- One loop of self-adhesive EPDM D-seal on the box's front edges.
- A continuous (piano) hinge laid flat across the seam between the left side and the door edge. No recess to cut. It comes 610 long: trim 10 mm with a hacksaw.
  - No-hacksaw option: 4 × 50 mm butt hinges. Their leaves are 20 mm wide, so they overhang the 18 mm door edge by about 2 mm.
- Fit the hinge with the door held on 3 mm shims, so the hinge side of the seal is already squeezed.
- Two over-centre toggle latches on the right pull the door onto the seal.

**Viewing window: yes, and it is easy.** One extra cut with the 102 mm hole saw in the door, covered on the outside by a 150 × 150 mm clear plastic sheet on a ring of the same seal, 4 screws. About 20 minutes. It lets you look without opening the door, which would pause weighing and dump the warm air. Bunnings only sells large, expensive acrylic sheets, so use the clear front from a cheap photo frame. Skip the cut if you don't want it.

**Vents and mesh.**
- Exhaust: 76 mm hole in the roof, centre 60 mm from the rear edge. Fan screwed on top, blowing up, with fly screen clamped under it.
- Intakes: one 76 mm hole in each side, centre 130 mm up from the panel's bottom end and 90 mm from the rear edge. Fly screen on the outside.
- Mesh fixing: an 80 mm fan guard over each intake clamps the screen (Jaycar YX2511, listed at $3.95). Without guards: 4 screws with washers at the corners.

**Rack.** One 330 × 240 hook board bolted rigidly under the load cell's free end, with 12 screw-in stainless hooks (4 across × 3 deep, 80 × 90 mm apart). The load cell's fixed end bolts through the roof. Nothing else touches the board, hooks or meat.

**Heater.** The baking tray stands vertically on the lower back wall on four 18 mm pine blocks, bottom edge 80 mm above the floor, pads on the side facing the wall. The rack sits 20 mm forward of centre, so the back row of strips stays 80 mm clear of the tray.

## Check numbers
From `box_checks.txt`:

| Check | Result |
|---|---|
| Gap from the longest strip to the drip-tray rim | 24.8 mm |
| Hook board to side walls / strips to side walls | 19.5 mm / 34.5 mm |
| Strips to the door / back row to heater tray | 80 mm / 82 mm |
| Heat loss | 3.7 W per °C |
| Box temperature, heater flat out, main drying | 21.8 °C in a 16 °C room, 25.8 °C in a 20 °C room, holds 28 °C in a 26 °C room |
| Fan airflow | 27 m³/h (15 needed) |
| 18 AWG wire needed | 1400 mm red, 1350 mm black (2000 of each bought) |

**Two things to know:**
- **Stuck-on heater:** with the fan dead and the heater stuck on, this box reaches about **42 °C** in a 26 °C room (31 °C if the fan still runs). That is higher than the 39 °C I quoted for a bigger, thinner plywood box. It would ruin a batch; it is not a fire risk. The cheap guard, if you want one later, is a 40 °C normally-closed thermal switch in the MOSFET's signal wire.
- **10 kg load cell:** a full rack is 6.8 kg and the cell is safe to 15 kg. Don't lean on the rack while hanging strips. The 20 kg cell is a drop-in replacement.

## Hardware list (Bunnings)
Prices from Bunnings' site on 2026-11-13, except the rows marked 9 Nov (checked then).

| Item | I/N | Qty | Each | Total |
|---|---|---|---|---|
| [Specrite 1200 × 405 × 18 mm pine panel](https://www.bunnings.com.au/specrite-1200-x-405-x-18mm-timber-multi-use-pine-panel_p0419611) | 0419611 | 3 | $29.00 | $87.00 |
| [Taskmaster 610 × 27 mm continuous hinge](https://www.bunnings.com.au/taskmaster-610-x-27mm-black-matte-continuous-hinge_p0445949) | 0445949 | 1 | $13.24 | $13.24 |
| [Goliath 55 mm fastener with catch plate](https://www.bunnings.com.au/goliath-55mm-faster-with-catch-plate_p0128677) (toggle latch) | 0128677 | 2 | $1.85 | $3.70 |
| [Syneco 9 × 5.5 mm × 5 m D-type door seal](https://www.bunnings.com.au/syneco-9-x-5-5mm-x-5m-d-type-door-seal_p4062594) (EPDM) | 4062594 | 1 | $3.76 | $3.76 |
| [Zenith 8G × 50 mm timber screws, 18 pack](https://www.bunnings.com.au/zenith-8g-x-50mm-zinc-plated-hinge-long-threads-countersunk-head-timber-screws-18-pack_p2420075) (carcass, 12 used) | 2420075 | 1 | $5.16 | $5.16 |
| [Zenith 8G × 40 mm timber screws, 25 pack](https://www.bunnings.com.au/zenith-8g-x-40mm-galvanised-countersunk-rib-head-timber-screws-25-pack_p2410097) (back 16, heater 4) | 2410097 | 1 | $5.24 | $5.24 |
| [Zenith 6G × 40 mm timber screws, 25 pack](https://www.bunnings.com.au/zenith-6g-x-40mm-zinc-plated-hinge-long-threads-countersunk-head-timber-screws-25-pack_p2420071) (fan 4, electronics box 2) | 2420071 | 1 | $5.16 | $5.16 |
| [Pinnacle 3.5 × 16 mm timber screws, 45 pack](https://www.bunnings.com.au/pinnacle-3-5-x-16mm-black-countersunk-timber-screw-45-pack_p2400065) (hinge, latches, window, mesh) | 2400065 | 2 | $3.38 | $6.76 |
| [Cabot's Cabothane clear, water-based, 500 mL](https://www.bunnings.com.au/cabot-s-500ml-satin-water-based-cabothane-clear-polyurethane_p1522368) | 1522368 | 1 | $37.50 | $37.50 |
| [Parfix PVA wood glue 250 mL](https://www.bunnings.com.au/parfix-250ml-pva-wood-glue-250ml_p1232802) | 1232802 | 1 | $7.80 | $7.80 |
| [Taskmaster 316 stainless ceiling hook, 2 pack](https://www.bunnings.com.au/taskmaster-85-x-4-8-x-24mm-316-stainless-steel-ceiling-hook-2-pack_p0238008) (9 Nov) | 0238008 | 6 | $5.03 | $30.18 |
| [Jumbuck foil trays 325 × 262 × 63, 20 pack](https://www.bunnings.com.au/jumbuck-rectangular-foil-trays-20-pack_p1132857) (9 Nov) | 1132857 | 1 | $12.98 | $12.98 |
| [Permastik adhesive screen patches, 3 pack](https://www.bunnings.com.au/permastik-200mm-x-150mm-adhesive-screen-patches-3-pack_p0057159) (fly screen; 9 Nov) | 0057159 | 1 | $6.78 | $6.78 |
| [Pinnacle M4 × 30 stainless bolts and nuts, 12 pack](https://www.bunnings.com.au/pinnacle-m4-x-30mm-stainless-steel-hex-head-bolts-and-nuts-12-pack_p0247305) (9 Nov) | 0247305 | 1 | $5.26 | $5.26 |
| [Zenith M5 × 35 stainless bolts and nuts, 4 pack](https://www.bunnings.com.au/zenith-m5-x-35mm-316-stainless-steel-round-head-bolt-and-nut-4-pack_p2310749) (9 Nov) | 2310749 | 1 | $5.70 | $5.70 |
| [Pinnacle M5 stainless nuts, 12 pack](https://www.bunnings.com.au/pinnacle-m5-stainless-steel-hex-nuts-12-pack_p0130529) (spacers; 9 Nov) | 0130529 | 1 | $3.36 | $3.36 |
| [M4 washers](https://www.bunnings.com.au/pinnacle-m4-stainless-steel-flat-washer-12-pack_p0130531) + [M5 washers](https://www.bunnings.com.au/pinnacle-m5-stainless-steel-flat-washer-12-pack_p0130532), 12 packs (9 Nov) | 0130531, 0130532 | 1 + 1 | $2.33, $2.46 | $4.79 |
| [DETA 6 mm cable clips, 20 pack](https://www.bunnings.com.au/deta-6mm-black-round-cable-clips-20-pack_p0126976) | 0126976 | 1 | $2.32 | $2.32 |
| **Materials** | | | | **$246.69** |
| [Craftright 16-piece hole-saw set](https://www.bunnings.com.au/craftright-16-piece-holesaw-set_p6372275) (includes 76 and 102 mm; cuts 25 mm deep) | 6372275 | 1 | $22.98 | $22.98 |
| [Craftright 500 mm hand saw](https://www.bunnings.com.au/craftright-500mm-hand-saw_p0490022) (9 Nov) | 0490022 | 1 | $6.98 | $6.98 |
| **With tools** | | | | **$276.65** |

**Not from Bunnings:** window sheet (clear front of a cheap photo frame), 2 × 80 mm fan guards (optional, Jaycar YX2511), aluminium baking tray for the heater.

**Not verified:** the ceiling hook's thread length (the drawings allow for a 70 mm drop) and the hinge pack's screw count (the 16 mm screws above cover it).

**Other tools:** drill; bits 2.5, 3, 4.5, 5.5 and 10 mm; countersink; screwdriver; square; tape measure; junior hacksaw (hinge); sandpaper; brush.

## Wires
BOX-04 has the full schedule. The lengths you cut:

| Wire | Length |
|---|---|
| Heater pair W8/W9 (18 AWG, red and black) | 1000 mm each |
| Power wiring inside the electronics box (18 AWG) | 4 × 100 mm red; 1 × 150 + 2 × 100 mm black |
| SHT41 sensor (4 wires) | 350 mm each: use 40 cm jumpers |
| Door reed switch (3 wires) | 300 mm each |
| All other jumpers inside the electronics box | 100–250 mm |
| Fan's own lead | must reach 330 mm (it is about 400) |
| Load cell's own lead | must reach 320 mm: extend all four cores if it is shorter |

## Build order
1. **Cut** the panels (BOX-02). Mark parts P1–P7.
2. **Drill** the vent holes, cable holes and load-cell bolt holes (BOX-02). Cut the window if you want it.
3. **Dry-fit**, then glue and screw: sides to roof and floor, then the back. Check it is square before the glue sets.
4. **Seal** every surface with polyurethane, including the hook board, door and blocks. Leave to cure.
5. **Rack:** screw the 12 hooks into the hook board. Bolt the load cell to the roof, then the board to the cell (BOX-03 detail A).
6. **Door:** stick the seal around the front edges. Hold the door on 3 mm shims, screw on the hinge, then the two latches (details B and C). Fit the window.
7. **Vents:** fly screen and guards on the intakes; fly screen and fan on the roof (details D and E).
8. **Heater:** pads onto the tray, tray onto its four blocks on the back wall (detail G).
9. **Electronics:** mount the box on the roof, run the wires to the lengths in BOX-04.
10. **Test empty** for 24 hours before the first batch.
