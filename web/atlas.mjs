// North at the top. The same world-space bearing used by the compass
// determines the destination, including moving encounter targets.
export function drawAtlas(canvas, log, h, route, missions, districts, vows, tracking, toggle) {
  const c = canvas.getContext("2d");
  const flags = h[28],
    late = !!(flags & 1024),
    x = h[35],
    z = h[36],
    yaw = h[37];
  const target = [x - Math.sin(yaw + h[22]) * h[21], z - Math.cos(yaw + h[22]) * h[21]];
  const scale = late ? 1.86 : 4.1;
  const point = (u, v) => [480 + u * scale, (late ? 618 : 556) + v * scale];
  const shade = c.createRadialGradient(480, 310, 30, 480, 310, 590);
  shade.addColorStop(0, "#203939");
  shade.addColorStop(1, "#0a1a21");
  c.fillStyle = shade;
  c.fillRect(0, 0, 960, 680);
  // Relief hatching stays fixed when the map is opened a second time.
  const ranges = late
    ? [
        [180, 444, 152],
        [774, 332, 169],
        [370, 32, 91],
        [730, 631, 70],
      ]
    : [
        [134, 62, 87],
        [770, 86, 118],
        [58, 628, 114],
        [860, 633, 140],
        [293, 326, 50],
      ];
  c.save();
  for (const [a, b, size] of ranges) {
    for (let j = 0; j < 9; j++) {
      c.beginPath();
      for (let k = 0; k <= 84; k++) {
        const arc = (Math.PI * k) / 42;
        const r =
          (0.26 + j * 0.14) *
          size *
          (1 + 0.105 * Math.sin(arc * 3 + a) + 0.08 * Math.cos(arc * 7 + b) + 0.04 * Math.cos(arc * 14));
        c.lineTo(a + Math.cos(arc) * r, b + Math.sin(arc) * r * 0.76);
      }
      c.closePath();
      c.fillStyle = "#8b966807";
      c.fill();
      c.strokeStyle = "#a4b28035";
      c.lineWidth = 1.4;
      c.stroke();
    }
  }
  for (let i = 0; i < 145; i++) {
    const a = 60 + 840 * (Math.sin(i * 92.1) * 0.5 + 0.5),
      b = 58 + 565 * (Math.cos(i * 31.82) * 0.5 + 0.5);
    if ((late && Math.abs(a - 480) < 192) || (!late && Math.abs(a - 490) < 170)) continue;
    c.translate(a, b);
    c.strokeStyle = "#779b815e";
    c.lineWidth = 1.8;
    c.beginPath();
    c.moveTo(-6, 4);
    c.lineTo(0, -10);
    c.lineTo(6, 4);
    c.lineTo(-6, 4);
    c.moveTo(0, 4);
    c.lineTo(0, 9);
    c.stroke();
    c.translate(-a, -b);
  }
  c.restore();
  c.strokeStyle = "#d2b77a60";
  c.lineWidth = 1;
  c.strokeRect(11, 11, 938, 658);
  c.strokeRect(16, 16, 928, 648);
  c.lineJoin = "round";
  c.lineCap = "round";
  function line(points, ink, width) {
    c.strokeStyle = ink;
    c.lineWidth = width;
    c.beginPath();
    points.forEach(([u, v]) => c.lineTo(...point(u, v)));
    c.stroke();
  }
  for (let i = 0; i < 16; ++i) {
    line(
      [
        [-120 + i * 16, -310],
        [-120 + i * 16, 40],
      ],
      "#c6a8791a",
      1,
    );
    line(
      [
        [-190, 20 - i * (late ? 23 : 11)],
        [190, 20 - i * (late ? 23 : 11)],
      ],
      "#c6a8791a",
      1,
    );
  }
  // Follow the terrain paths in Terrain.cpp and ValeLayout.h.
  // prettier-ignore
  const roads = late ? [
    [[0,16],[0,-42],[0,-48],[7,-76],[4,-94],[-6,-122],[0,-162],[0,-205],[0,-263]],
    [[-4,-61],[-31,-72],[-55,-88],[-69,-96],[-56,-114],[-4,-126]],
    [[6,-133],[27,-142],[51,-157],[70,-163],[65,-184],[39,-188],[4,-197]],
    [[14,-228],[33,-242],[52,-272],[31,-284],[8,-256]]
  ] : [
    [[0,17],[0,8],[-1,2],[0,-6],[3,-23],[-2,-36],[2,-51],[0,-72]],
    [[0,-6],[-9,-10],[-18,-12],[-27,-17],[-27,-26]],
    [[0,-6],[10,-8],[17,-15],[26,-20],[36,-23],[43,-37]],
    [[-27,-21],[-42,-33],[-43,-48],[-30,-55],[-24,-64],[0,-68]],
    [[-16,-30],[-16,-51]],[[26,-20],[28,-35],[28,-47],[22,-56],[3,-66]],
    [[-27,-21],[-43,-21],[-59,-15],[-77,-19],[-89,-34],[-82,-56],[-75,-75],[-51,-103],[-39,-102],[-26,-91],[-16,-70]],
    [[41,-38],[57,-40],[62,-49],[73,-49],[86,-68],[74,-89],[61,-103],[45,-106],[33,-106],[12,-104],[-26,-91]]
  ];
  if (!late) {
    const river = Array.from({ length: 155 }, (_, i) => [33 + 3.2 * Math.sin((i - 100) * 0.099), i - 130]);
    line(river, "#749292", 17);
    line(river, "#255568", 14);
    for (const z of [-23, -47, -106]) {
      const x = 33 + 3.2 * Math.sin((z + 30) * 0.099);
      line(
        [
          [x - 3.4, z],
          [x + 3.4, z],
        ],
        "#d6ac72",
        6,
      );
    }
  }
  for (const road of roads) {
    line(road, "#0a1c21", 8);
    line(road, "#b19463", 4);
  }
  c.save();
  c.translate(63, 84);
  c.fillStyle = "#eed6a0";
  c.textAlign = "center";
  c.font = "22px Cinzel,serif";
  c.fillText("N", 0, -31);
  for (let i = 0; i < 8; i++) {
    c.beginPath();
    c.moveTo(-4, 0);
    c.lineTo(0, i % 2 === 0 ? -26 : -13);
    c.lineTo(4, 0);
    c.fill();
    c.rotate(Math.PI / 4);
  }
  c.restore();
  c.font = "24px Georgia,serif";
  const sites = late
    ? [
        [4, -38, "Aldric"],
        [-69, -96, "Ossuary"],
        [70, -163, "Cloister"],
        [52, -272, "Overlook"],
        [-14, -148, "Morwen"],
        [0, -242, "Crown"],
        [4, -56, "Fire"],
        [-5, -138, "Fire"],
        [5.5, -206, "Vaelen"],
      ]
    : [
        [-5, 2, "Hearth"],
        [-27, -24, "Chapel"],
        [26, -20, "Ferry"],
        [-30, -55, "Watch"],
        [0, -71, "Gate"],
        [-77, -19, "Mill"],
        [73, -49, "Orchard"],
        [-51, -103, "Glassfen"],
      ];
  for (const [u, v, name] of sites) {
    let [a, b] = point(u, v);
    c.fillStyle = "#efd9ae";
    c.fillRect(a - 4, b - 4, 8, 8);
    c.textAlign = u < 0 ? "right" : "left";
    if (name === "Morwen") b -= 11;
    const offset = u < 0 ? -14 : 14;
    c.strokeStyle = "#12252b";
    c.lineWidth = 5;
    c.strokeText(name, a + offset, b + 7);
    c.fillText(name, a + offset, b + 7);
  }
  const vow = vows[h[51]],
    step = h[52];
  const optional = [h[53], h[54]];
  if (step < 2) {
    c.beginPath();
    c.arc(...point(...optional), 12, 0, Math.PI * 2);
    c.strokeStyle = "#64edd5";
    c.lineWidth = 5;
    c.stroke();
  }
  c.setLineDash([8, 9]);
  line([[x, z], tracking ? optional : target], tracking ? "#64edd5" : "#ffce6c", 3);
  c.setLineDash([]);
  c.save();
  c.translate(...point(...target));
  c.rotate(Math.PI / 4);
  c.fillStyle = "#ffc960";
  c.fillRect(-10, -10, 20, 20);
  c.restore();
  c.save();
  c.translate(...point(x, z));
  c.rotate(-yaw);
  c.fillStyle = "#f8ffff";
  c.beginPath();
  c.moveTo(0, -17);
  c.lineTo(11, 12);
  c.lineTo(0, 6);
  c.lineTo(-11, 12);
  c.closePath();
  c.strokeStyle = "#062730";
  c.lineWidth = 5;
  c.stroke();
  c.fill();
  c.restore();
  log.replaceChildren();
  const add = (tag, txt, parent = log) => {
    const el = document.createElement(tag);
    el.textContent = txt;
    parent.append(el);
    return el;
  };
  add("small", districts[h[12]] + "  ·  " + Math.round(h[21]) + " m");
  add("h3", missions[h[45]] || "Journey’s end");
  add("p", "Gold marks your main quest. Teal marks your vow.");
  const list = add("ul", "");
  const steps = late
    ? [
        [h[47] & 8, "Meet Aldric"],
        [(h[48] & 7) === 7, "Cleanse three shrines"],
        [h[25], "Recover a relic"],
        [h[47] & 16, "Find Morwen"],
        [h[47] & 512 || (h[47] & 7) >= 3, "Lift the mire curse"],
        [false, "Reach the crown"],
      ]
    : [
        [flags & 1, "Meet the Keeper"],
        [flags & (1 << 21), (route & 1 ? "West" : "East") + " pilgrim flame"],
        [flags & 4, "Chapel seal"],
        [flags & 32, "River seal"],
        [flags & (1 << 22), "Silence the Cantor"],
        [flags & (1 << 23), (route & 4 ? "West" : "East") + " beacon"],
      ];
  for (const [done, name] of steps) add("li", (done ? "✓  " : "◇  ") + name, list);
  const side = add("section", "");
  side.className = "vow";
  add("small", step === 2 ? "✓ VOW FULFILLED" : "OPTIONAL VOW  ·  " + (step + 1) + " / 2", side);
  add("h3", vow[0], side);
  if (step < 2) add("p", vow[3], side).className = "vow-story";
  if (step < 2) {
    const meters = Math.round(Math.hypot(x - optional[0], z - optional[1]));
    add("p", vow[step + 1] + " · " + meters + " m", side);
    const button = add("button", tracking ? "Track main quest" : "Track vow", side);
    button.id = "track-vow";
    button.onclick = toggle;
  }
  add("small", "+15 max health  ·  +600 points", side);
  add("small", h[4] + " foes defeated  ·  " + h[15] + " points");
}
