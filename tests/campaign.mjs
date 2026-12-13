// Exercise the compiled game through its existing save/restore and input APIs.
// Runs in the browser test harness. Move to legal ground near each objective,
// then let simulation ticks validate targeting, progression and checkpoint state.
async (n) => {
  const check = (ok, label) => {
    if (!ok) throw Error(label + " " + JSON.stringify(hud()));
  };
  const hud = () => n.HEAPF32.slice(n._vale_hud() >> 2, (n._vale_hud() >> 2) + 55);
  const capture = () => {
    n._vale_capture_resume();
    return n.HEAPF32.slice(n._vale_resume_buffer() >> 2, (n._vale_resume_buffer() >> 2) + 16);
  };
  function step(button = 0, ticks = 1, move = 0) {
    for (let i = 0; i < ticks; i++) n._vale_step(0.035, 0, move, 0, 0, button);
    return hud();
  }
  const restore = (data) => {
    n.HEAPF32.set(data, n._vale_resume_buffer() >> 2);
    n._vale_restore_resume(1);
  };
  function place(x, z, expected = 0, r = 2) {
    const data = capture();
    for (const a of [0, 1.57, -1.57, Math.PI, 0.785, -0.785, 2.35, -2.35]) {
      const px = x + Math.sin(a) * r,
        pz = z + Math.cos(a) * r;
      for (let y = -2; y <= 6; y += 0.3) {
        data.set([px, y, pz, a, -0.1]);
        restore(data);
        let result = capture();
        if (Math.abs(result[0] - px) > 0.03 || Math.abs(result[2] - pz) > 0.03) continue;
        const u = step();
        if (!expected || u[26] === expected) return u;
        break;
      }
    }
    throw Error("No interaction " + expected + " at " + x + "," + z + " HUD " + [...hud()]);
  }
  function act(x, z, expected) {
    place(x, z, expected);
    const res = step(64);
    console.log("Interact", expected, "task", res[45], "message", res[27], "hp", res[0]);
    return res;
  }
  const gl = WebGL2RenderingContext.prototype;
  const draw = gl.drawElements;
  // No need to rasterize the accelerated frames. Physics and missions run unchanged.
  gl.drawElements = () => {};
  try {
    check(step()[45] === 10, "arrival");
    const u = step(0, 35, 1);
    check(u[36] < 9, "movement");
    check(act(0, -0.5, 1)[45] === 21, "Keeper");
    const route = JSON.parse(localStorage.getItem("vale-resume-v1")).route;
    const bx = route & 1 ? -11 : 12;
    check(act(bx, -10, 23)[38] === 100, "basin");
    check(step(128)[38] === 0, "pulse");
    act(-27, -20, 3);
    check(act(-32.5, -25, 4)[45] === 31, "moon");
    n._vale_reset();
    check(step()[28] & (1 << 19), "save partial puzzle");
    act(-27, -28, 5);
    check(act(-21.5, -25, 6)[28] & 4, "seal");
    check(act(26, -20, 7)[45] === 33, "ferryman");
    check(act(40, -38, 8)[45] === 34, "locket");
    check(act(26, -20, 7)[45] === 22, "river seal");
    const cx = route & 2 ? -6 : 7,
      cz = route & 2 ? -35 : -33;
    place(cx, cz, 0, 7);
    let h = step();
    check(h[24] === 6, "cantor");
    for (let i = 0; i < 550 && !(h[28] & (1 << 22)); i++) {
      h = n._vale_step(0.05, 0, 0, -hud()[22], 0, hud()[50] ? 16 : 2);
      h = hud();
    }
    check(h[45] === 23, "cantor defeated");
    const vowId = (route >> 3) & 3;
    check(h[51] === vowId, "vale vow assigned");
    act(
      ...[
        [-45, -32, 11],
        [43, -61, 12],
        [-16, -40.2, 10],
        [-77, -19, 14],
      ][vowId],
    );
    h = hud();
    check(h[52] === 1, "vale vow unlocked");
    const maxHealth = h[1] + 15;
    h = act(h[53], h[54], 25);
    check(h[52] === 2 && h[1] === maxHealth && h[27] === 47, "rescue reward");
    n._vale_reset();
    h = step();
    check(h[52] === 2 && h[1] === maxHealth, "rescue saved once");
    check(act(route & 4 ? -7 : 8, route & 4 ? -62 : -61, 24)[45] === 13, "beacon");
    act(0, -71, 13);
    h = step(0, 50);
    check(h[28] & 1024, "citadel");
    act(4.2, -38.5, 20);
    place(0, -45);
    check(step()[45] === 1, "gate");
    act(4.5, -56, 18);
    act(-20, -68, 17);
    act(20, -84, 17);
    act(0, -106, 17);
    check(hud()[45] === 36, "relic guidance");
    act(-26, -88, 19);
    check(hud()[45] === 37, "relic progress");
    n._vale_reset();
    h = step();
    check(h[46] === 1 && h[36] < -52 && h[1] === maxHealth + 25 && h[17] === 4 && h[45] === 37, "checkpoint");
    act(-14, -148, 21);
    place(0, -162);
    check(step()[45] === 3, "altar");
    check(hud()[51] === 4 + (route >> 5), "citadel vow assigned");
    if (hud()[51] === 4) place(-28, -92);
    if (hud()[51] === 6) act(5.5, -206, 22);
    h = hud();
    check(h[52] === 1, "spirit vow unlocked");
    h = act(h[53], h[54], 25);
    check(h[52] === 2 && h[1] === maxHealth + 40 && h[27] === 48, "spirit freed");
    n._vale_reset();
    h = step();
    check(h[52] === 2 && h[1] === maxHealth + 40, "vow persisted");
    place(0, -242);
    check(hud()[11] === 1, "crown");
    console.log("Campaign completed on route", route);
  } finally {
    gl.drawElements = draw;
  }
};
