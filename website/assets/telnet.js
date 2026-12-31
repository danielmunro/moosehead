/* Interpret Telnet commands without losing state across WebSocket frames. */
(function (root) {
  class TelnetParser {
    static passwordCommand(value) {
      const match = value.match(/^\s*(\S+)\s/);
      return !!match && match[1].length <= 8 && "password".startsWith(match[1].toLowerCase());
    }
    static sensitive(value, echo) {
      return !echo || TelnetParser.passwordCommand(value) || /^[0-9a-f]{8}$/i.test(value);
    }
    constructor(onEcho) {
      this.state = "data";
      this.command = 0;
      this.onEcho = onEcho;
    }
    feed(bytes) {
      const output = [];
      for (const byte of bytes) {
        switch (this.state) {
          case "data":
            if (byte === 255) this.state = "iac";
            else output.push(byte);
            break;
          case "iac":
            if (byte === 255) { output.push(byte); this.state = "data"; }
            else if (byte >= 251 && byte <= 254) { this.command = byte; this.state = "option"; }
            else if (byte === 250) this.state = "sub";
            else this.state = "data";
            break;
          case "option":
            if (byte === 1 && (this.command === 251 || this.command === 252)) {
              this.onEcho(this.command === 252);
            }
            this.state = "data";
            break;
          case "sub":
            if (byte === 255) this.state = "sub-iac";
            break;
          case "sub-iac":
            this.state = byte === 240 ? "data" : "sub";
            break;
        }
      }
      return new Uint8Array(output);
    }
  }
  root.MHSTelnetParser = TelnetParser;
  if (typeof module !== "undefined") module.exports = TelnetParser;
})(globalThis);
