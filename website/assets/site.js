for (const button of document.querySelectorAll("[data-copy]")) {
  button.addEventListener("click", async () => {
    try {
      await navigator.clipboard.writeText(button.dataset.copy);
      const label = button.textContent;
      button.textContent = "COPIED";
      setTimeout(() => {
        button.textContent = label;
      }, 2000);
    } catch (_) {
      button.textContent = "COPY UNAVAILABLE";
    }
  });
}

async function updateStatus() {
  const title = document.querySelector("#status-title");
  if (!title) return;
  const detail = document.querySelector("#status-detail");
  const version = document.querySelector("#status-version");
  const icon = document.querySelector("#status-icon");
  try {
    const response = await fetch("/api/status", {
      cache: "no-store",
      signal: AbortSignal.timeout(5000),
    });
    if (!response.ok) throw new Error("Status unavailable");
    const data = await response.json();
    title.textContent = data.online
      ? "Game service responding"
      : "We can't reach the game";
    detail.textContent = data.online
      ? "The game API is responding. Your next adventure is waiting."
      : "The status check could not reach the game. Try again shortly.";
    version.textContent = data.online && data.build ? data.build : "—";
    icon.textContent = data.online ? "✓" : "!";
    icon.className = "status-icon " + (data.online ? "online" : "offline");
  } catch (_) {
    title.textContent = "Status unavailable";
    detail.textContent =
      "The status service could not be reached. Try again shortly.";
    version.textContent = "—";
    icon.textContent = "!";
    icon.className = "status-icon offline";
  }
}
const refresh = document.querySelector("#status-refresh");
if (refresh) {
  refresh.addEventListener("click", updateStatus);
  updateStatus();
}

const referenceSearch = document.querySelector("#reference-search");
if (referenceSearch) {
  const cards = [...document.querySelectorAll(".reference-card")];
  const count = document.querySelector("#reference-count");
  referenceSearch.addEventListener("input", () => {
    const query = referenceSearch.value.trim().toLowerCase();
    let visible = 0;
    for (const card of cards) {
      card.hidden = !card.textContent.toLowerCase().includes(query);
      if (!card.hidden) visible++;
    }
    count.textContent = query
      ? `${visible} matching ${visible === 1 ? "entry" : "entries"}`
      : "";
  });
}

const areaSearch = document.querySelector("#area-search");
if (areaSearch) {
  const rows = [...document.querySelectorAll(".area-row")];
  const count = document.querySelector("#area-count");
  const empty = document.querySelector("#area-empty");
  areaSearch.addEventListener("input", () => {
    const query = areaSearch.value.trim().toLowerCase();
    let visible = 0;
    for (const row of rows) {
      row.hidden = !row.textContent.toLowerCase().includes(query);
      if (!row.hidden) visible++;
    }
    count.textContent = query ? `${visible} matching ${visible === 1 ? "area" : "areas"}` : "";
    empty.hidden = visible !== 0;
  });
}
