(() => {
  const output = document.querySelector("#game-terminal");
  if (!output) return;
  const input = document.querySelector("#game-input");
  const form = document.querySelector("#game-command");
  const status = document.querySelector("#game-connection");
  const connectButton = document.querySelector("#game-connect");
  const disconnectButton = document.querySelector("#game-disconnect");
  const submit = document.querySelector("#game-submit");
  const terminal = new Terminal({
    cursorBlink: false,
    disableStdin: true,
    scrollback: 5000,
    fontFamily: 'ui-monospace, SFMono-Regular, Menlo, Consolas, monospace',
    fontSize: 15,
    lineHeight: 1.25,
    theme: { background: '#101916', foreground: '#edf0e7', cursor: '#d3b67d' },
  });
  const fit = new FitAddon.FitAddon();
  terminal.loadAddon(fit);
  terminal.open(output);
  function resizeTerminal() {
    if (output.clientWidth && output.clientHeight) fit.fit();
  }
  resizeTerminal();
  window.addEventListener("resize", resizeTerminal);
  if (window.ResizeObserver) new ResizeObserver(resizeTerminal).observe(output);

  let socket = null;
  let echo = true;
  let history = [];
  let historyIndex = 0;
  const encoder = new TextEncoder();
  function updateInputMode() {
    const hidden = !echo || MHSTelnetParser.passwordCommand(input.value);
    input.type = hidden ? "password" : "text";
    input.autocomplete = !echo ? "current-password" : "off";
  }
  input.addEventListener("input", updateInputMode);
  let parser;
  function resetParser() {
    parser = new MHSTelnetParser((enabled) => {
      echo = enabled;
      if (!enabled && input.selectionStart === 0 && input.selectionEnd === input.value.length) {
        input.value = "";
      }
      updateInputMode();
    });
  }
  function setConnected(connected, message) {
    status.textContent = message;
    status.classList.toggle("online", connected);
    input.disabled = !connected;
    submit.disabled = !connected;
    connectButton.hidden = connected;
    disconnectButton.hidden = !connected;
    if (connected) input.focus();
  }
  function connect() {
    if (socket && socket.readyState <= WebSocket.OPEN) return;
    resetParser();
    const protocol = location.protocol === "https:" ? "wss:" : "ws:";
    socket = new WebSocket(`${protocol}//${location.host}/ws/play`);
    socket.binaryType = "arraybuffer";
    status.textContent = "Connecting…";
    connectButton.disabled = true;
    socket.addEventListener("open", () => {
      connectButton.disabled = false;
      setConnected(true, "Connected");
    });
    socket.addEventListener("message", (event) => {
      if (!(event.data instanceof ArrayBuffer)) return;
      const data = parser.feed(new Uint8Array(event.data));
      if (data.length) terminal.write(data);
    });
    socket.addEventListener("close", () => {
      connectButton.disabled = false;
      echo = true;
      input.type = "text";
      input.value = "";
      setConnected(false, "Disconnected");
      terminal.write("\r\n[Disconnected. Select Connect to start a new session.]\r\n");
    });
    socket.addEventListener("error", () => { status.textContent = "Connection unavailable"; });
  }
  form.addEventListener("submit", (event) => {
    event.preventDefault();
    if (!socket || socket.readyState !== WebSocket.OPEN) return;
    const command = input.value.replace(/[\x00-\x1f\x7f]/g, "");
    const bytes = encoder.encode(command + "\n");
    if (bytes.length > 255) {
      status.textContent = "That command is too long.";
      return;
    }
    const sensitive = MHSTelnetParser.sensitive(command, echo);
    if (!sensitive) {
      terminal.write(command + "\r\n");
      if (command) {
        history.push(command);
        if (history.length > 100) history.shift();
      }
    } else {
      terminal.write("\r\n");
    }
    historyIndex = history.length;
    input.value = sensitive ? "" : command;
    updateInputMode();
    input.focus();
    if (!sensitive) input.select();
    socket.send(bytes);
  });
  input.addEventListener("keydown", (event) => {
    if (!echo || (event.key !== "ArrowUp" && event.key !== "ArrowDown")) return;
    event.preventDefault();
    historyIndex = Math.max(0, Math.min(history.length, historyIndex + (event.key === "ArrowUp" ? -1 : 1)));
    input.value = history[historyIndex] || "";
  });
  connectButton.addEventListener("click", connect);
  disconnectButton.addEventListener("click", () => { if (socket) socket.close(); });
  connect();
})();
