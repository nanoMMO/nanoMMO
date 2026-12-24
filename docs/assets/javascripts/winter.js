// Snow behind the text and a string of lights under the header, by the reader's calendar.
(() => {
  const on = true; // turns both off
  const now = new Date();
  const day = (now.getMonth() + 1) * 100 + now.getDate();
  const snowing = on && (day >= 1201 || day <= 229); // 1 December to the end of February
  const lit = on && (day >= 1201 || day <= 106); // 1 December to 6 January
  const still = matchMedia("(prefers-reduced-motion: reduce)");

  const snow = () => {
    const canvas = document.createElement("canvas");
    canvas.className = "docs-snow";
    canvas.setAttribute("aria-hidden", "true");
    document.body.append(canvas);
    const ink = canvas.getContext("2d");
    let flakes = [];
    let width = 0;
    let height = 0;
    let last = 0;
    let timer = 0;
    let frame = 0;

    const fit = () => {
      const scale = Math.min(devicePixelRatio, 1.5);
      width = innerWidth;
      height = innerHeight;
      canvas.width = width * scale;
      canvas.height = height * scale;
      ink.setTransform(scale, 0, 0, scale, 0, 0);
      const count = Math.min(40, Math.round((width * height) / 36000));
      flakes = Array.from({ length: count }, (_, i) => {
        const near = (i / count) ** 2; // most of them small and far
        return {
          x: Math.random() * width,
          y: Math.random() * height,
          radius: 1 + 2 * near,
          fall: 14 + 26 * near + 6 * Math.random(), // px/s
          sway: 8 + 14 * Math.random(), // px
          phase: Math.random() * 7,
        };
      });
    };

    const draw = (time) => {
      timer = setTimeout(() => (frame = requestAnimationFrame(draw)), 25); // 30 frames a second
      const passed = Math.min(0.1, (time - last) / 1000);
      last = time;
      ink.clearRect(0, 0, width, height);
      for (const flake of flakes) {
        flake.y += flake.fall * passed;
        if (flake.y > height + 5) {
          flake.y = -5;
          flake.x = Math.random() * width;
        }
        flake.phase += passed * 0.6;
        ink.globalAlpha = 0.2 + 0.2 * flake.radius;
        ink.beginPath();
        ink.arc(flake.x + Math.sin(flake.phase) * flake.sway, flake.y, flake.radius, 0, Math.PI * 2);
        ink.fill();
      }
    };

    const run = () => {
      clearTimeout(timer);
      cancelAnimationFrame(frame);
      ink.fillStyle = getComputedStyle(canvas).color;
      ink.clearRect(0, 0, width, height);
      if (still.matches || document.hidden) return;
      last = performance.now();
      draw(last);
    };
    fit();
    run();
    // A phone's address bar changes the height as the page scrolls.
    addEventListener("resize", () => {
      if (innerWidth === width && innerHeight <= height) return;
      fit();
      run();
    });
    document.addEventListener("visibilitychange", run);
    still.addEventListener("change", run);
    // The switch between light and dark changes the snow's color.
    new MutationObserver(run).observe(document.body, { attributeFilter: ["data-md-color-scheme"] });
  };

  // A face and its shade per bulb.
  const bulbColors = [
    ["#e8323c", "#94121f"],
    ["#ffd34d", "#c98a12"],
    ["#58c26a", "#1f6b45"],
    ["#6fb6ff", "#2c5f9e"],
    ["#ff9a4a", "#b3501a"],
  ];
  const sag = 7; // px, as are the next two
  const nails = 170;
  const gap = 28;
  const groups = 4; // of bulbs that dim together

  const lights = () => {
    const string = document.createElement("div");
    string.className = "docs-lights";
    string.setAttribute("aria-hidden", "true");
    document.body.append(string);

    const hang = () => {
      const width = document.body.clientWidth;
      const swags = Math.max(2, Math.round(width / nails));
      const span = width / swags;
      const each = Math.round(span / gap);
      let wire = "M0 0";
      for (let i = 0; i < swags; ++i) wire += `Q${(i + 0.5) * span} ${sag * 2} ${(i + 1) * span} 0`;
      const bulbs = Array.from({ length: swags * each }, (_, i) => {
        const along = ((i % each) + 0.5) / each;
        const x = (Math.floor(i / each) + along) * span;
        const y = 4 * sag * along * (1 - along);
        const [face, shade] = bulbColors[i % bulbColors.length];
        return { group: (i * 7 + Math.floor(i / 5)) % groups, face, shade, at: `translate(${x.toFixed(1)} ${y.toFixed(1)})` };
      });
      const svg = (body, name = "") => `<svg class="${name}" width="${width}" height="19" viewBox="0 0 ${width} 19">${body}</svg>`;
      const glass = "M0 2.6C2.4 3.6 3 6 2.2 7.8C1.6 9.2 .7 10.2 0 10.9C-.7 10.2 -1.6 9.2 -2.2 7.8C-3 6 -2.4 3.6 0 2.6Z";
      // The unlit bulbs are one layer, and the lit faces a layer per group, whose opacity the compositor fades.
      const unlit = bulbs.map((b) => `<path transform="${b.at}" d="${glass}" fill="${b.shade}" stroke="#12070a" stroke-width=".8"/>`);
      const layers = Array.from({ length: groups }, (_, group) =>
        svg(bulbs.filter((b) => b.group === group).map((b) => `<path transform="${b.at}" d="${glass}" fill="${b.face}"/>`).join(""), "docs-lit"),
      );
      string.innerHTML = svg(`<path class="docs-wire" d="${wire}"/>${unlit.join("")}`) + layers.join("");
    };
    hang();
    let width = document.body.clientWidth;
    addEventListener("resize", () => {
      if (document.body.clientWidth === width) return;
      width = document.body.clientWidth;
      hang();
    });
  };

  if (snowing) snow();
  if (lit) lights();
})();
