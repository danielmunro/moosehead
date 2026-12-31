const assert = require('assert');
const Parser = require('../website/assets/telnet.js');

class Element {
  constructor() {
    this.listeners = {};
    this.classList = {toggle() {}};
    this._value = '';
    this.type = 'text';
    this.clientWidth = 800;
    this.clientHeight = 400;
    this.selectionStart = this.selectionEnd = 0;
  }
  set value(value) { this._value = value; this.selectionStart = this.selectionEnd = value.length; }
  get value() { return this._value; }
  addEventListener(name, handler) { this.listeners[name] = handler; }
  trigger(name, event = {}) { this.listeners[name](event); }
  focus() { global.document.activeElement = this; }
  select() { this.selectionStart = 0; this.selectionEnd = this.value.length; }
}
const elements = {};
for (const id of ['game-terminal', 'game-input', 'game-command', 'game-connection', 'game-connect', 'game-disconnect', 'game-submit']) {
  elements[`#${id}`] = new Element();
}
global.document = { querySelector: selector => elements[selector], activeElement: null };
global.window = { addEventListener() {}, ResizeObserver: undefined };
global.location = { protocol: 'https:', host: 'example.test' };
global.MHSTelnetParser = Parser;
const writes = [];
global.Terminal = class { loadAddon() {} open() {} write(value) { writes.push(value); } };
global.FitAddon = { FitAddon: class { fit() {} } };
global.WebSocket = class {
  static OPEN = 1;
  constructor() { this.readyState = 0; this.listeners = {}; this.sent = []; global.socket = this; }
  addEventListener(name, handler) { this.listeners[name] = handler; }
  send(bytes) { this.sent.push(new TextDecoder().decode(bytes)); }
  emit(name, event = {}) { this.listeners[name](event); }
};
require('../website/assets/client.js');
const input = elements['#game-input'];
const form = elements['#game-command'];
const send = () => form.trigger('submit', {preventDefault() {}});
socket.readyState = WebSocket.OPEN;
socket.emit('open');
input.value = 'look';
global.document.activeElement = elements['#game-submit'];
send();
assert.strictEqual(document.activeElement, input);
assert.deepStrictEqual([input.value, input.selectionStart, input.selectionEnd], ['look', 0, 4]);
send();
assert.deepStrictEqual(socket.sent, ['look\n', 'look\n']);
socket.emit('message', {data: Uint8Array.from([255, 251, 1]).buffer});
assert.strictEqual(input.value, '');
assert.strictEqual(input.type, 'password');
input.value = 'secret';
send();
assert.strictEqual(input.value, '');
assert(!writes.includes('secret\r\n'));
socket.emit('message', {data: Uint8Array.from([255, 252, 1]).buffer});
input.value = 'password old new';
input.trigger('input');
assert.strictEqual(input.type, 'password');
send();
assert.strictEqual(input.value, '');
assert(!writes.includes('password old new\r\n'));
input.value = 'a1b2c3d4';
send();
assert.strictEqual(input.value, '');
input.trigger('keydown', {key: 'ArrowUp', preventDefault() {}});
assert.strictEqual(input.value, 'look');
console.log('Browser client input tests passed');
