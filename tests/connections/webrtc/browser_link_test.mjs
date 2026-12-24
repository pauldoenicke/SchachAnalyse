// SPDX-License-Identifier: GPL-3.0-or-later
// Runs browser_link.js in Node.js with an invented WebRTC: node browser_link_test.mjs <browser_link.js>
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

class FakeChannel {
  readyState = "open";
  bufferedAmount = 0;
  send(bytes) {
    this.bufferedAmount += bytes.length;
  }
  close() {
    this.readyState = "closed";
  }
}

class FakePeer extends EventTarget {
  static all = [];
  static generateCertificate = async () => ({});
  iceGatheringState = "complete";
  connectionState = "new";
  signalingState = "stable";
  isClosed = false;
  constructor() {
    super();
    FakePeer.all.push(this);
  }
  createDataChannel() {
    return (this.channel = new FakeChannel());
  }
  createOffer = async () => ({ type: "offer", sdp: "own" });
  createAnswer = async () => ({ type: "answer", sdp: "own" });
  async setLocalDescription(description) {
    this.localDescription = description;
  }
  close() {
    this.isClosed = true;
  }
}

globalThis.RTCPeerConnection = FakePeer;
const Module = {};
new Function("Module", readFileSync(process.argv[2], "utf8"))(Module);
const settle = () => new Promise((resolve) => setTimeout(resolve, 5));

const events = [];
const settings = { isHost: true, stun: "", gathering: 1000, channel: 0, largestBacklog: 100 };
const link = Module.schachanalyseCreateLink(settings, (event) => {
  events.push(event);
  if (event === "closed")
    link.start(); // as HostPairing does
});

link.start();
await settle();
assert.deepEqual(events, ["described"]);
FakePeer.all[0].channel.onopen();

// Several messages over the limit end the connection once, not from within send(), and leave the next attempt alone.
assert.equal(link.send(new Uint8Array(90)), true);
for (let i = 0; i < 5; ++i)
  assert.equal(link.send(new Uint8Array(90)), false);
assert.deepEqual(events, ["described", "opened"]);
await settle();
assert.deepEqual(events, ["described", "opened", "closed", "described"]);
assert.equal(FakePeer.all.length, 2);
assert.equal(FakePeer.all[1].isClosed, false);
FakePeer.all[1].channel.onopen();
assert.equal(events.at(-1), "opened");

// Nothing follows after close().
link.send(new Uint8Array(200));
link.close();
await settle();
assert.equal(events.at(-1), "opened");
process.exit();
