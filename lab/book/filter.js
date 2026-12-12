const query = document.querySelector("#query");
const group = document.querySelector("#group");
function filter() {
  const words = query.value.trim().toLowerCase().split(/\s+/);
  let count = 0;
  for (const link of document.querySelectorAll("#list a")) {
    const text = link.textContent.toLowerCase() + content[link.getAttribute("href").split(".")[0]];
    link.hidden = (group.value && group.value !== link.dataset.group) ||
                  !words.every(word => text.includes(word));
    if (!link.hidden) count++;
  }
  document.querySelector("#empty").hidden = count > 0;
}
query.addEventListener("input", filter);
group.addEventListener("change", filter);
window.addEventListener("pageshow", filter);
