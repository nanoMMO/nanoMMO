// Pointing at a box in a diagram (docs/theme/diagrams.py), or at a group, lights the lines that touch it
// and the boxes at their other ends, and dims the rest. A box in a group lights the group's lines too, as
// those are its lines. The listeners sit on the document, which keeps them working as Material swaps pages.
(() => {
  const light = (svg, el) => {
    svg.classList.toggle("lit", !!el);
    const ids = el ? [el.dataset.id, el.dataset.group].filter(Boolean) : [];
    const layer = svg.querySelector(".edges");
    const near = new Set();
    for (const edge of svg.querySelectorAll(".edge")) {
      const on = ids.includes(edge.dataset.a) || ids.includes(edge.dataset.b);
      edge.classList.toggle("on", on);
      if (on) {
        layer.appendChild(edge);
        near.add(edge.dataset.a).add(edge.dataset.b);
      }
    }
    // A group's boxes light with it, but not the boxes beside the one pointed at.
    const own = el?.dataset.group;
    for (const thing of svg.querySelectorAll("[data-id]")) {
      const group = thing.dataset.group;
      const lit = thing === el || near.has(thing.dataset.id) || ids.includes(thing.dataset.id) || (!!group && group !== own && near.has(group));
      thing.classList.toggle("near", !!el && lit);
    }
  };
  const find = (target) => {
    const svg = target instanceof Element ? target.closest(".docs-diagram svg") : null;
    return [svg, svg ? target.closest("[data-id]") : null];
  };
  const point = (event) => {
    const [svg, el] = find(event.target);
    if (svg) light(svg, el);
  };
  const leave = (event) => {
    const [svg] = find(event.target);
    if (svg && !(event.relatedTarget instanceof Element && svg.contains(event.relatedTarget))) light(svg, null);
  };
  document.addEventListener("pointerover", point);
  document.addEventListener("focusin", point);
  document.addEventListener("pointerout", leave);
  document.addEventListener("focusout", leave);
})();
