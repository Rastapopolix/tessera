/* SPDX-License-Identifier: GPL-3.0-only
 * The whole family: a tile for each of Theo's projects, on every project's page. This one file feeds them all
 * (https://rastapopolix.github.io/tessera/family/family.js), so a new project is added here, once:
 *   1. its logo in this folder (not its maker's mark: the mark says who made it, the logo what it is), on black; and its
 *      light one, NAME-day.svg, for light pages (web/family/day.py makes them)
 *   2. a line in FAMILY, and its words in each language of WORDS
 * A page has   <div data-family="reel">plain links, for when this file can't load</div>   and this script after it;
 * data-family is the page's own project, shown as YOU ARE HERE. The tiles are in a shadow root: the page's styles don't
 * reach them, except its text colour (and its Tessera Mono, for the names). The heading above them is the page's own. */
(function () {
  "use strict";
  var me = document.currentScript, base = me ? me.src.replace(/[^\/]*$/, "") : "https://rastapopolix.github.io/tessera/family/";
  var SITE = "https://rastapopolix.github.io/";
  /* a line under the tiles; not on the pages that ask for it in their own words */
  var KOFI = "https://ko-fi.com/Rastapopolix", OWN_KOFI = ["tessera", "cosmati"];
  /* [id, name, its page ("" = not live yet: no link), logo, colour, state, colour on a light page]; state: out, test, soon, beta, web, game */
  /* on the FM-1: the places first (a grid, a horizon), then the machines (round); a logo is one of Tessera's inks, its own
   * (the notes' docs/design/new-firmware.md, 8b; drawn by its tools/logos/logos.py) */
  var FAMILY = [
    ["fm1", [
      ["tessera", "Tessera", SITE + "tessera/", "tessera.svg", "#ffd020", "out", "#222222"],
      ["insular", "Insular", SITE + "insular/", "insular.svg", "#ff9028", "test", "#643c08"],
      ["carpincho", "Carpincho", SITE + "carpincho/", "carpincho.svg", "#88c0ff", "test", "#1e328c"],
      ["soft-wax", "Soft Wax", SITE + "soft-wax/", "soft-wax.svg", "#f0f0f0", "out", "#000000"],
      ["reel", "Reel", SITE + "reel/", "reel.svg", "#40e0d0", "test", "#005054"],
      ["rinse", "Rinse", SITE + "rinse/", "rinse.svg", "#ff58b0", "test", "#8c102e"],
      ["ferric", "Ferric", SITE + "ferric/", "ferric.svg", "#ffb0d8", "test", "#8c102e"],
      ["achuma", "Achuma", SITE + "achuma/", "achuma.svg", "#60ff80", "test", "#105422"],
      ["strofa", "Strofa", SITE + "strofa/", "strofa.svg", "#c096ff", "test", "#642882"],
      ["unari", "Unari", SITE + "unari/", "unari.svg", "#ffe296", "out", "#643c08"]]],
    ["computer", [
      ["cosmati", "Cosmati", SITE + "tessera/plugin/", "cosmati.svg", "#ffd020", "beta", "#643c08"],
      ["spalla", "Spalla", SITE + "spalla/", "spalla.svg", "#ff7064", "web", "#8c102e"],
      ["taccola", "Taccola", SITE + "taccola/", "taccola.svg", "#b8bccc", "test", "#40445a"],
      ["wasen", "Wasen", SITE + "wasen/", "wasen.svg", "#f0f0f0", "game", "#000000"]]]
  ];
  var WORDS = {
    en: { which: "Not sure which one?", pick: "Pick by what you want to do", note: "The FM-1 holds one firmware at a time. Back up anything you want to keep, then install another. You can always come back.",
      kofi: "All of these are free and open source. If one has given you some good hours, you can buy me a coffee on Ko-fi.",
      fm1: "On the FM-1", computer: "Computer and browser", here: "You are here",
      out: "Released", test: "Test build", soon: "Coming soon", beta: "Beta", web: "Web app", game: "Web game",
      tessera: "Modular in a box. Synth plays its own sounds; MIDI drives your gear", "soft-wax": "Dub chords and a four-line delay you play",
      reel: "Six tape loops that never line up the same way twice", rinse: "Chops and layers drum breaks, with an 808 bass", ferric: "A remote, a map and a memory for a W/ tape, through crow", achuma: "Cross two cacti and grow new phrases from them",
      strofa: "Play a phrase and it grows into a whole piece, which you go on shaping",
      unari: "A drone you play by tuning it, in five kinds, from India to a furnace",
      insular: "Build a small city and let signals walk its streets", carpincho: "Steer a capybara round a pond: where it swims is the chord and the melody",
      cosmati: "Tessera as a plugin or an app: eight tracks and extra engines", spalla: "Plan a jam, then follow the countdown", taccola: "Draw shapes and gates, and monome crow plays them as voltages", wasen: "Steer a small boat with the notes you play" },
    es: { which: "¿No sabes cuál?", pick: "Elige según lo que quieras hacer", note: "El FM-1 guarda un solo firmware a la vez. Haz una copia de lo que quieras conservar e instala otro. Siempre puedes volver.",
      kofi: "Todos son libres y de código abierto. Si alguno te ha dado buenas horas, puedes invitarme a un café en Ko-fi.",
      fm1: "En el FM-1", computer: "Ordenador y navegador", here: "Estás aquí",
      out: "Publicado", test: "En pruebas", soon: "Próximamente", beta: "Beta", web: "App web", game: "Juego web",
      tessera: "Un modular en una caja. Synth toca sus propios sonidos; MIDI maneja tu equipo", "soft-wax": "Acordes dub y un delay de cuatro líneas que se toca",
      reel: "Seis bucles de cinta que nunca coinciden dos veces igual", rinse: "Corta y superpone breaks de batería, con un bajo 808", ferric: "Mando, mapa y memoria para una cinta de W/, a través de crow", achuma: "Cruza dos cactus y cultiva frases nuevas",
      strofa: "Toca una frase y crece hasta ser una pieza entera, que sigues moldeando",
      unari: "Un dron que se toca afinándolo, de cinco clases, de la India a un horno",
      insular: "Construye una pequeña ciudad y deja que las señales recorran sus calles", carpincho: "Guía a un carpincho por un estanque: donde nada están el acorde y la melodía",
      cosmati: "Tessera como plugin o aplicación: ocho pistas y más motores", spalla: "Planea una jam y sigue la cuenta atrás", taccola: "Dibuja formas y gates, y monome crow los toca como voltajes", wasen: "Guía una barquita con las notas que tocas" },
    it: { which: "Non sai quale?", pick: "Scegli in base a cosa vuoi fare", note: "L'FM-1 contiene un solo firmware alla volta. Fai una copia di ciò che vuoi tenere, poi installane un altro. Puoi sempre tornare indietro.",
      kofi: "Sono tutti liberi e open source. Se uno ti ha regalato qualche bella ora, puoi offrirmi un caffè su Ko-fi.",
      fm1: "Sull'FM-1", computer: "Computer e browser", here: "Sei qui",
      out: "Pubblicato", test: "Versione di prova", soon: "In arrivo", beta: "Beta", web: "App web", game: "Gioco web",
      tessera: "Un modulare in una scatola. Synth suona da solo; MIDI guida i tuoi strumenti", "soft-wax": "Accordi dub e un delay a quattro linee da suonare",
      reel: "Sei loop di nastro che non si allineano mai due volte allo stesso modo", rinse: "Taglia e sovrappone break di batteria, con un basso 808", ferric: "Telecomando, mappa e memoria per un nastro di W/, tramite crow", achuma: "Incrocia due cactus e coltiva nuove frasi",
      strofa: "Suona una frase e diventa un brano intero, che continui a modellare",
      unari: "Un bordone che si suona accordandolo, di cinque tipi, dall'India a una fornace",
      insular: "Costruisci una piccola città e lascia che i segnali ne percorrano le strade", carpincho: "Guida un capibara in uno stagno: dove nuota sono l'accordo e la melodia",
      cosmati: "Tessera come plugin o app: otto tracce e altri motori", spalla: "Prepara una jam, poi segui il conto alla rovescia", taccola: "Disegna forme e gate, e monome crow li suona come tensioni", wasen: "Guida una barchetta con le note che suoni" },
    de: { which: "Nicht sicher, welche?", pick: "Wähle nach dem, was du machen willst", note: "Auf den FM-1 passt immer nur eine Firmware. Sichere, was du behalten willst, und installiere eine andere. Zurück geht es jederzeit.",
      kofi: "Alle sind frei und quelloffen. Wenn dir eines davon ein paar gute Stunden geschenkt hat, kannst du mir auf Ko-fi einen Kaffee spendieren.",
      fm1: "Auf dem FM-1", computer: "Computer und Browser", here: "Du bist hier",
      out: "Erschienen", test: "Testversion", soon: "Demnächst", beta: "Beta", web: "Web-App", game: "Webspiel",
      tessera: "Ein Modularsystem in einer Kiste. Synth spielt eigene Klänge, MIDI steuert deine Geräte", "soft-wax": "Dub-Akkorde und ein vierfaches Delay zum Spielen",
      reel: "Sechs Bandschleifen, die nie zweimal gleich zusammentreffen", rinse: "Zerschneidet und schichtet Drum-Breaks, mit 808-Bass", ferric: "Fernbedienung, Karte und Gedächtnis für ein W/-Band, über crow", achuma: "Kreuze zwei Kakteen und züchte daraus neue Phrasen",
      strofa: "Spiel eine Phrase: Sie wächst zu einem ganzen Stück, das du weiter formst",
      unari: "Ein Bordun, den du durch Stimmen spielst, in fünf Arten, von Indien bis zum Hochofen",
      insular: "Baue eine kleine Stadt und lass Signale durch ihre Straßen laufen", carpincho: "Lenke ein Wasserschwein durch einen Teich: Wo es schwimmt, sind Akkord und Melodie",
      cosmati: "Tessera als Plugin oder App: acht Spuren und weitere Engines", spalla: "Plane einen Jam und folge dann dem Countdown", taccola: "Zeichne Formen und Gates, und monome crow spielt sie als Spannungen", wasen: "Lenke ein kleines Boot mit den Noten, die du spielst" },
    fr: { which: "Vous hésitez ?", pick: "Choisissez selon ce que vous voulez faire", note: "Le FM-1 ne contient qu'un firmware à la fois. Sauvegardez ce que vous voulez garder, puis installez-en un autre. Vous pouvez toujours revenir.",
      kofi: "Tous sont libres et open source. Si l'un d'eux vous a offert quelques bonnes heures, vous pouvez m'offrir un café sur Ko-fi.",
      fm1: "Sur le FM-1", computer: "Ordinateur et navigateur", here: "Vous êtes ici",
      out: "Disponible", test: "Version de test", soon: "Bientôt", beta: "Bêta", web: "App web", game: "Jeu web",
      tessera: "Un modulaire dans une boîte. Synth joue ses propres sons ; MIDI pilote vos machines", "soft-wax": "Des accords dub et un delay à quatre lignes à jouer",
      reel: "Six boucles de bande qui ne s'alignent jamais deux fois de la même façon", rinse: "Découpe et superpose des breaks de batterie, avec une basse 808", ferric: "Télécommande, carte et mémoire pour une bande de W/, via crow", achuma: "Croisez deux cactus et cultivez de nouvelles phrases",
      strofa: "Jouez une phrase : elle devient un morceau entier, que vous continuez à façonner",
      unari: "Un bourdon qui se joue en l'accordant, de cinq sortes, de l'Inde au haut fourneau",
      insular: "Construisez une petite ville et laissez les signaux parcourir ses rues", carpincho: "Guidez un capybara dans un étang : là où il nage, l'accord et la mélodie",
      cosmati: "Tessera en plugin ou en application : huit pistes et d'autres moteurs", spalla: "Préparez une jam, puis suivez le compte à rebours", taccola: "Dessinez des formes et des gates, et monome crow les joue en tensions", wasen: "Guidez une petite barque avec les notes que vous jouez" },
    pt: { which: "Não sabe qual?", pick: "Escolha pelo que você quer fazer", note: "O FM-1 guarda um firmware de cada vez. Faça uma cópia do que quiser manter e instale outro. Você sempre pode voltar.",
      kofi: "Todos são livres e de código aberto. Se algum te deu boas horas, você pode me pagar um café no Ko-fi.",
      fm1: "No FM-1", computer: "Computador e navegador", here: "Você está aqui",
      out: "Lançado", test: "Versão de teste", soon: "Em breve", beta: "Beta", web: "App web", game: "Jogo web",
      tessera: "Um modular numa caixa. O Synth toca seus próprios sons; o MIDI comanda seu equipamento", "soft-wax": "Acordes dub e um delay de quatro linhas para tocar",
      reel: "Seis loops de fita que nunca se alinham duas vezes do mesmo jeito", rinse: "Corta e sobrepõe breaks de bateria, com um baixo 808", ferric: "Controle, mapa e memória para uma fita do W/, via crow", achuma: "Cruze dois cactos e cultive novas frases",
      strofa: "Toque uma frase e ela cresce até virar uma peça inteira, que você continua moldando",
      unari: "Um drone que se toca afinando, de cinco tipos, da Índia a uma fornalha",
      insular: "Construa uma pequena cidade e deixe os sinais andarem por suas ruas", carpincho: "Guie uma capivara por um lago: onde ela nada estão o acorde e a melodia",
      cosmati: "A Tessera como plugin ou aplicativo: oito pistas e mais motores", spalla: "Planeje uma jam e siga a contagem regressiva", taccola: "Desenhe formas e gates, e o monome crow os toca como tensões", wasen: "Guie um barquinho com as notas que você toca" },
    ko: { which: "무엇을 고를지 모르겠나요?", pick: "하고 싶은 것으로 골라 보세요", note: "FM-1에는 펌웨어가 한 번에 하나만 들어갑니다. 남겨 둘 것을 백업한 뒤 다른 펌웨어를 설치하세요. 언제든 되돌아올 수 있습니다.",
      kofi: "모두 무료 오픈 소스입니다. 즐거운 시간을 보냈다면 Ko-fi에서 커피 한 잔을 사 주세요.",
      fm1: "FM-1에서", computer: "컴퓨터와 브라우저", here: "현재 페이지",
      out: "출시됨", test: "테스트 빌드", soon: "출시 예정", beta: "베타", web: "웹 앱", game: "웹 게임",
      tessera: "상자 속의 모듈러. Synth는 자체 소리를 내고, MIDI는 내 장비를 연주합니다", "soft-wax": "더브 코드와 직접 연주하는 네 줄 딜레이",
      reel: "결코 똑같이 겹치지 않는 여섯 개의 테이프 루프", rinse: "드럼 브레이크를 자르고 쌓으며, 808 베이스를 더합니다", ferric: "crow를 통해 W/ 테이프를 조작하고, 지도로 보고, 자리를 기억합니다", achuma: "선인장 두 그루를 교배해 새로운 프레이즈를 길러 보세요",
      strofa: "프레이즈 하나를 연주하면 곡 전체로 자라고, 계속 다듬을 수 있습니다",
      unari: "조율하며 연주하는 드론. 인도에서 용광로까지 다섯 가지",
      insular: "작은 도시를 짓고 신호가 거리를 걷게 하세요", carpincho: "카피바라를 연못에서 이끌어 보세요. 헤엄치는 곳이 코드와 멜로디가 됩니다",
      cosmati: "플러그인이나 앱으로 쓰는 Tessera: 여덟 트랙과 추가 엔진", spalla: "잼을 계획하고 카운트다운을 따라가세요", taccola: "모양과 게이트를 그리면 monome crow가 전압으로 연주합니다", wasen: "연주하는 음으로 작은 배를 움직여 보세요" },
    ja: { which: "どれにするか迷ったら", pick: "やりたいことから選べます", note: "FM-1に入るファームウェアは一度に一つです。残したいものをバックアップしてから、別のものを入れてください。いつでも戻せます。",
      kofi: "どれも無料のオープンソースです。楽しい時間を過ごせたなら、Ko-fi でコーヒーをおごってください。",
      fm1: "FM-1で", computer: "コンピューターとブラウザー", here: "このページ",
      out: "公開中", test: "テスト版", soon: "近日公開", beta: "ベータ版", web: "ウェブアプリ", game: "ウェブゲーム",
      tessera: "箱の中のモジュラー。Synthは自分の音を鳴らし、MIDIは手持ちの機材を鳴らします", "soft-wax": "ダブコードと、演奏できる4ラインのディレイ",
      reel: "二度と同じ重なり方をしない6本のテープループ", rinse: "ドラムブレイクを刻んで重ね、808ベースを加えます", ferric: "crowを通してW/のテープを操作し、地図で見て、場所を覚えます", achuma: "二つのサボテンを掛け合わせて、新しいフレーズを育てます",
      strofa: "フレーズを弾くと一曲に育ち、そこからさらに形を整えられます",
      unari: "調律しながら弾くドローン。インドから溶鉱炉まで五種類",
      insular: "小さな街をつくり、信号に通りを歩かせましょう", carpincho: "池のカピバラを導きます。泳ぐ場所がコードとメロディーになります",
      cosmati: "プラグインやアプリとして使うTessera：8トラックと追加エンジン", spalla: "ジャムを計画し、カウントダウンに沿って演奏", taccola: "形やゲートを描くと、monome crowが電圧として鳴らします", wasen: "弾いた音で小さな舟を動かします" }
  };
  var CSS = ":host{display:block;container-type:inline-size}*{box-sizing:border-box}" +
    ".px{font-family:'Tessera Mono',ui-monospace,monospace;font-size:16px;line-height:18px;font-weight:400;text-transform:uppercase;letter-spacing:0}" +
    "p,.d{font-family:ui-monospace,'SF Mono',Menlo,Consolas,'Liberation Mono',monospace;text-transform:none;letter-spacing:0}p{margin:0;max-width:62ch;font-size:14px;line-height:22px}h3{margin:28px 0 14px}ul{list-style:none;margin:0;padding:0;display:grid;grid-template-columns:repeat(4,minmax(0,140px));gap:24px 16px}" +
    ".t{display:flex;flex-direction:column;gap:12px;color:inherit;text-decoration:none}" +
    "img{display:block;width:100%;height:auto;aspect-ratio:1;object-fit:contain;padding:12%;background:#000;border:2px solid var(--c);image-rendering:pixelated}:host(:not(.dark)) .t{--c:var(--d)!important}:host(:not(.dark)) img{background:#ece8dc}:host(.dark) .lt,:host(:not(.dark)) .dk{display:none}" +
    "b{display:block;margin-bottom:4px}b{color:var(--c)}.w{margin-top:10px}.k{margin-top:28px}.w a,.k a{color:inherit;text-underline-offset:3px}.w a:hover,.k a:hover{text-decoration-thickness:2px}.w a:focus-visible,.k a:focus-visible{outline:2px solid currentColor;outline-offset:3px}" +
    ".d{display:block;font-size:12px;line-height:17px;overflow-wrap:break-word}i{display:inline-block;font-style:normal;margin-top:8px;opacity:.72}" +
    ".here img{outline:2px solid var(--c);outline-offset:3px}.here i{opacity:1;background:var(--c);color:#000;padding:2px 2px 0;letter-spacing:-1px}:host(:not(.dark)) .here i{color:#ece8dc}" +
    "a:hover img,a:focus-visible img{outline:2px solid currentColor;outline-offset:3px}a:hover b{text-decoration:underline;text-decoration-thickness:2px;text-underline-offset:3px}a:focus-visible{outline:none}" +
    /* Tessera on its own, then the nine made on it, three by three as its own tiles (Theo, 2026-12-31); with room, the others in a fourth column beside them, row by row: four fit, beside Tessera and the nine */
    ".f ul{grid-template-columns:repeat(3,minmax(0,150px))}.f section:first-child li:first-child{grid-column:1/-1}.f section:first-child li:first-child .t{flex-direction:row;align-items:center;gap:16px}.f section:first-child li:first-child img{width:calc((100% - 32px)/3);flex:none;padding:3.7%}" +
    "@container (min-width:600px){.f{display:grid;grid-template-columns:repeat(3,minmax(0,150px)) minmax(0,16px) minmax(0,150px);grid-template-rows:repeat(2,auto) repeat(3,auto);gap:24px 16px;margin-top:28px}.f section{display:grid;grid-template:subgrid/subgrid;grid-row:1/-1;grid-column:1/4}.f section+section{grid-column:5}" +
    ".f h3{margin:0;grid-column:1/-1;align-self:end}.f ul{display:grid;grid-template:subgrid/subgrid;grid-row:2/-1;grid-column:1/-1;gap:inherit}}" +
    "@container (max-width:519px){.f ul{grid-template-columns:minmax(0,1fr);gap:16px}.t,.f section:first-child li:first-child .t{flex-direction:row;align-items:center;gap:18px}img,.f section:first-child li:first-child img{width:84px;flex:none;padding:9px}i{margin-top:5px}}";

  function esc(s) { return s.replace(/&/g, "&amp;").replace(/</g, "&lt;"); }
  function lang() { var l = (document.documentElement.lang || "en").slice(0, 2); return WORDS[l] ? l : "en"; }
  function img(c, f) { return '<img class="' + c + '" src="' + base + f + '" alt="" width="140" height="140" loading="lazy">'; }
  function html(here, w) {
    return "<style>" + CSS + "</style><p>" + esc(w.note) + '</p><p class="w">' + esc(w.which) + ' <a href="' + SITE + '#pick">' + esc(w.pick) + '</a></p><div class="f">' + FAMILY.map(function (g) {
      return '<section><h3 class="px">' + esc(w[g[0]]) + "</h3><ul>" + g[1].map(function (f) {
        var me = f[0] === here, link = f[2] && !me, tag = link ? 'a href="' + f[2] + '"' : "div" + (me ? ' aria-current="page"' : "");
        return "<li><" + tag + ' class="t' + (me ? " here" : "") + '" style="--c:' + f[4] + ";--d:" + f[6] + '">' + img("dk", f[3]) + img("lt", f[3].replace(".", "-day.")) + '<span><b class="px">' +
          f[1] + '</b><span class="d">' + esc(w[f[0]]) + '</span><i class="px">' + esc(me ? w.here : w[f[5]]) + "</i></span></" + (link ? "a" : "div") + "></li>";
      }).join("") + "</ul></section>";
    }).join("") + "</div>" + (OWN_KOFI.indexOf(here) < 0 ? '<p class="k">' + esc(w.kofi).replace("Ko-fi", '<a href="' + KOFI + '">Ko-fi</a>') + "</p>" : "");
  }
  /* a light page has the light logos and the FM-1's inks for light (tools/gen_ui_palettes.py's LIGHT_INKS on LIGHT_BG): its own would be too pale to read */
  function dark(el) {
    for (; el; el = el.parentElement) {
      var c = getComputedStyle(el).backgroundColor.match(/[\d.]+/g);
      if (c && (c.length < 4 || +c[3] > 0.5)) return 0.3 * c[0] + 0.6 * c[1] + 0.1 * c[2] < 110;
    }
    /* no ground at all: a plain white page, or one whose stylesheet hasn't come yet (looked at again when it has): till then night, as most are, unless its class says day */
    var r = document.documentElement;
    return document.readyState !== "complete" && !/\b(day|light)\b/.test(r.className + " " + (r.getAttribute("data-theme") || ""));
  }
  /* One choice of day or night for all of them (Theo, 2026-12-29). Each site keeps its own, in this one browser's storage, as they share an address. A press on
   * any goes to them all from here; one made on a page without this file is found on the next that has it. Nothing chosen: each site's own way */
  var ALL = "family-mode", DAYS = ["day", "night"], LIGHTS = ["light", "dark"], KEYS = {
    tessera: ["tessera-theme", LIGHTS], cosmati: ["tessera-theme", LIGHTS], "soft-wax": ["softwax-theme", DAYS], wasen: ["wasen-theme", LIGHTS] };
  FAMILY.forEach(function (g) { g[1].forEach(function (f) { KEYS[f[0]] = KEYS[f[0]] || [f[0] + "-theme", DAYS]; }); });
  function chosen(id) { var k = KEYS[id], v = k && localStorage.getItem(k[0]); return !k ? null : v === k[1][0] ? "day" : v === k[1][1] ? "night" : null; }      /* (a page not listed here: none) */
  function agree(here) {                                   /* the newest choice, now everybody's; null: none made */
    try {
      var was = localStorage.getItem(ALL), own = chosen(here), ids = Object.keys(KEYS), now = null;
      if (own && own !== was) now = own;
      else {
        var other = ids.map(chosen).filter(function (v) { return v && v !== was; });
        now = !other.length ? was : was || other.every(function (v) { return v === other[0]; }) ? other[0] : null;
      }
      if (now !== "day" && now !== "night") return null;
      ids.forEach(function (i) { localStorage.setItem(KEYS[i][0], KEYS[i][1][now === "day" ? 0 : 1]); });
      localStorage.setItem(ALL, now);
      return now;
    } catch (e) { return null; }
  }
  function follow(box) {                                   /* this page, if it shows the other one: by its own button, which knows what else to change */
    var now = agree(box.getAttribute("data-family")), b = document.getElementById("theme") || document.getElementById("light");
    if (now && b && (now === "night") !== dark(box)) b.click();
  }
  function start() {
    [].forEach.call(document.querySelectorAll("[data-family]"), function (box) {
      if (!box.attachShadow || box.shadowRoot) return;
      var root = box.attachShadow({ mode: "open" }), l = "";
      function draw() {
        if (l !== lang()) { l = lang(); root.innerHTML = html(box.getAttribute("data-family"), WORDS[l]); }
        box.classList.toggle("dark", dark(box));
      }
      function look() { draw(); follow(box); }
      draw();
      document.addEventListener("load", draw, true);        /* a stylesheet came, or an image */
      if (document.readyState === "complete") setTimeout(look, 0); else window.addEventListener("load", function () { setTimeout(look, 0); });
      window.addEventListener("pageshow", function (e) { if (e.persisted) look(); });      /* come back to with the Back button, as it was left */
      window.addEventListener("storage", function (e) { if (e.key === ALL) look(); });      /* chosen in another tab */
      if (window.matchMedia) { var q = matchMedia("(prefers-color-scheme: dark)"); if (q.addEventListener) q.addEventListener("change", draw); }
      new MutationObserver(function () { draw(); if (document.readyState === "complete") agree(box.getAttribute("data-family")); }).observe(document.documentElement, { attributes: true, attributeFilter: ["lang", "class", "data-theme", "style"] });
    });
  }
  if (typeof module === "object" && module.exports) { module.exports = { FAMILY: FAMILY, WORDS: WORDS }; return; }   /* (web/test_web.mjs) */
  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", start); else start();
})();
