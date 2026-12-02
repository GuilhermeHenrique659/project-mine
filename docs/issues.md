# Known issues

Problems we know about and have decided to fix later. Each entry says what goes wrong, who it hits, and what was decided. When one is fixed, remove it from here and update the pages that point to it.

## Power blackouts can be permanent

**What happens.** When a side's power demand exceeds its supply, every consumer of that side loses power at once, mines included (see [gameplay.md](gameplay.md), Power). A coal generator that runs out of coal then never gets more, since no coal is mined without power, and the whole side stays frozen.

**Who it hits.** The player and the AI bases alike. An AI base whose coal generators run dry freezes for good: no more building, and its barracks, unpowered, recruits nobody, so this is also what keeps most AI armies from appearing.

**How it shows in the AI.** In long simulations an AI base sometimes ends at a power line like `1000/2000` (produced / demanded) and stays there. The AI already avoids adding consumers its running generators cannot feed (`power_short()` in `scene/world/core/ai/ai_system.cpp`), but a generator that starves afterwards (its coal taken by the steelworks' haulers, or too far to haul fast enough) still blacks the base out.

**Decided.** Fix the rule for the player first, then apply the same fix to the AI (the `AiSystem`'s power guard, see [world-logic.md](world-logic.md), The AI). Options weighed:

- a brownout: when supply is short every consumer gets the same share of power and works that much slower, so a dip recovers by itself;
- mines that need no power, so coal always flows and generators always come back;
- a coal reserve kept for the generators (AI side), and a bigger power margin before adding consumers.
