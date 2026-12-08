// Shop NPC speech pools (docs/NPC-LINES.md). Lines with `v` have a recorded voice take at
// /audio/voice/npc-<name>/<v>.ogg (tools/voice-manifest.mjs); the rest are bubble-only.
// Pools: hi = greet/click (greetings, tips, jokes), buy = purchase reaction, sell = player sold, bye = player walked away.
export const NPC_VOICE = { consumables: 'mika', parts: 'jun', recipes: 'ate', tier3: 'rico', tier4: 'lola', outside: 'paco' };
const L = (t, v) => (v ? { t, v } : { t });
export const NPC_LINES = {
  mika: {
    hi: [L('Uy bossing! Snacks muna bago laban?', 'hi-1'), L('Potion before push, para sulit ang respawn!', 'hi-2'), L('Low HP? Dito ka muna, libre ang ngiti.', 'tip-1'),
      L('Pro tip: dalawang potion lagi sa bag, bossing.', 'tip-2'), L('Hello po! Ano pong order natin today?'), L('Mana low? May blue drink ako dito.'),
      L('Bawal mag-AFK sa pila, ha!'), L('Below Gilmore price pati snacks namin!'), L('Wag kang mag-alala, walang expiry ang potion ko.'), L('Open every day, kahit may boss fight!')],
    buy: [L('Thank you, bossing! Enjoy!', 'buy'), L('Sulit! Balik ka pag gutom ulit!'), L('Salamat po! Ingat sa lane!')],
    sell: [L("Sige, bibilhin ko 'yan!", 'sell')],
    bye: [L('Balik ka ha!', 'bye'), L('Ingat bossing, kain ka ulit!')],
  },
  jun: {
    hi: [L('Bossing! Anong parts natin today?', 'hi-1'), L('GPU check muna, tapos laban.', 'hi-2'), L('Damage build? Start ka sa sword parts.', 'tip-1'),
      L('Pro tip: armor muna kung puro physical ang kalaban.', 'tip-2'), L('Bagong dating, sealed pa ang box!'), L('Walang bottleneck sa parts ko, promise.'),
      L('Thermal paste? Joke lang, items lang dito.'), L('Free PC assembling, pero ikaw ang mag-a-assemble ng build mo.'), L('Ayan, tested and working lahat.'), L('Compatible lahat ng parts ko sa build mo.')],
    buy: [L('Thank you, bossing! Solid na build mo!', 'buy'), L('Ayos! Plug and play na \'yan!'), L('Salamat! Tested \'yan, walang DOA.')],
    sell: [L("Sige, bibilhin ko 'yan!", 'sell')],
    bye: [L('Balik ka ha!', 'bye'), L('Sige bossing, upgrade ulit next time!')],
  },
  ate: {
    hi: [L('Hi bossing! Tulungan kita sa build mo.', 'hi-1'), L('Pin mo ang goal mo, ako bahala sa listahan.', 'hi-2'), L('Recipe scroll lang ang kulang, auto-combine na.', 'tip-1'),
      L('Tip: kumpletuhin mo muna ang isang item bago mag-iba.', 'tip-2'), L('Ano ang hero mo? May build guide ako para diyan.'), L('Wag mong kalimutan ang boots, ha.'),
      L('Planado ang build, panalo ang laban.'), L('Huwag puro damage, bossing, kailangan mo rin mabuhay.'), L('Type ko lang dito ang next part mo.'), L('Sulit build, sulit laro!')],
    buy: [L('Thank you, bossing! Isang step na lang!', 'buy'), L('Ayan, malapit na ang build mo!'), L('Salamat! Galing ng pili mo!')],
    sell: [L("Sige, bibilhin ko 'yan!", 'sell')],
    bye: [L('Balik ka ha!', 'bye'), L('Good luck sa build, bossing!')],
  },
  rico: {
    hi: [L('Pro builds lang dito, bossing.', 'hi-1'), L('Ready ka na sa tier three?', 'hi-2'), L('Pang-late game ang mga \'to, ipon muna.', 'tip-1'),
      L('Tip: isang malakas na item, mas sulit kaysa tatlong mahina.', 'tip-2'), L('Hinigpitan ko na lahat ng turnilyo.'), L('Clean cable management, clean na laro.'),
      L('Overclocked pero stable, parang ako.'), L('Pag pro build, pro din dapat ang laro, ha.'), L('Test ko muna, saglit lang.'), L('May stress test na \'to, pasado.')],
    buy: [L('Thank you, bossing! Pro build ka na!', 'buy'), L('Ayos! Halimaw na \'yan!'), L('Salamat! Gamitin mo nang maayos, ha.')],
    sell: [L("Sige, bibilhin ko 'yan!", 'sell')],
    bye: [L('Balik ka ha!', 'bye'), L('Sige, kita tayo sa late game!')],
  },
  lola: {
    hi: [L('Halika, apo, tingnan mo ang flagship ko.', 'hi-1'), L('Pinakamagandang build, dito lang sa akin.', 'hi-2'), L('Apo, legendary items ay pinag-iipunan.', 'tip-1'),
      L('Payo ni Lola: huwag kang magmadali sa end game.', 'tip-2'), L('Pinupunasan ko pa ang showcase, saglit lang.'), L('Noong panahon ko, isang core lang ang CPU.'),
      L('Kumain ka na ba, apo? Bili ka muna ng item.'), L('Ang flagship, parang lola, matibay at maaasahan.'), L('Pinakamurang PC store sa universe, apo!'), L('Ingatan mo ang mga gamit mo, ha.')],
    buy: [L('Salamat, apo! Ingatan mo \'yan!', 'buy'), L('Ay, ang galing ng apo ko!'), L('Thank you, apo! Bagay sa\'yo!')],
    sell: [L("Sige, bibilhin ko 'yan, apo!", 'sell')],
    bye: [L('Balik ka ha, apo!', 'bye'), L('Mag-iingat ka, apo!')],
  },
  paco: {
    hi: [L('Psst, bossing! Rare stock, dito lang!', 'hi-1'), L('Bilang ko pa stocks, pero sige, tingin ka.', 'hi-2'), L('Rare components, pang-boss build \'to.', 'tip-1'),
      L('Tip: lumabas ka lang pag may kasama, delikado sa mid.', 'tip-2'), L('Limited stock, bossing, mabilis maubos.'), L('Isa, dalawa, tatlo... ay, sige, bili ka na.'),
      L('Original lahat, may resibo pa.'), L('Malayo ang base, pero sulit ang lakad.'), L('Walang tawad, pero may ngiti.'), L('Ako ang pinakasulit na trader sa mid!')],
    buy: [L('Thank you, bossing! Solid deal!', 'buy'), L('Ayos! Sulit ang lakad mo!'), L('Salamat! Bawas isa sa stock!')],
    sell: [L("Sige, bibilhin ko 'yan!", 'sell')],
    bye: [L('Balik ka ha!', 'bye'), L('Ingat sa daan, bossing!')],
  },
};
