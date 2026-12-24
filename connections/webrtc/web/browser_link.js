// SPDX-License-Identifier: GPL-3.0-or-later
// The part of BrowserLink (browser_link.cpp) that talks to the WebRTC of the browser. Uses nothing of the app, so that
// it also runs in a plain web page.

// Events: "described" with the own session description, "opened", "received" with a Uint8Array, "closed", "failed"
Module["schachanalyseCreateLink"] = function (settings, onEvent) {
  "use strict";
  // Browsers may leave their search for a way after some seconds. Candidates that are added again start it anew.
  const RETRY_INTERVAL = 10000;
  let certificates; // The identity stays the same as long as the link.
  let remote = null;
  let peer = null;
  let channel = null;
  let isOpen = false;
  let retry = 0;

  function end() {
    clearInterval(retry);
    if (channel)
      channel.onopen = channel.onclose = channel.onmessage = null;
    if (peer) {
      peer.onconnectionstatechange = peer.ondatachannel = null;
      // Closing the peer at once would lose what is still waiting in the channel.
      const closing = peer;
      if (isOpen)
        setTimeout(() => closing.close(), 2000);
      else
        closing.close();
      if (channel)
        channel.close();
    }
    peer = channel = null;
    isOpen = false;
  }

  function lose() {
    const wasOpen = isOpen;
    end();
    if (wasOpen)
      onEvent("closed");
  }

  function gathered(current) {
    return new Promise((resolve) => {
      const check = () => current.iceGatheringState === "complete" && resolve();
      current.addEventListener("icegatheringstatechange", check);
      setTimeout(resolve, settings.gathering);
      check();
    });
  }

  // The first part of the description names the other side, the rest is where it can be reached.
  function connectToRemote(current) {
    const candidates = remote.split("\r\n").filter((line) => line.startsWith("a=candidate:"));
    const add = () => {
      for (const line of candidates)
        current.addIceCandidate({ candidate: line.slice(2), sdpMLineIndex: 0 }).catch(() => {});
    };
    clearInterval(retry);
    retry = setInterval(() => !isOpen && add(), RETRY_INTERVAL);
    const sdp = remote.replace(/a=candidate:.*\r\n|a=end-of-candidates\r\n/g, "");
    return current.setRemoteDescription({ type: settings.isHost ? "answer" : "offer", sdp }).then(add);
  }

  async function begin(current) {
    const algorithm = { name: "ECDSA", namedCurve: "P-256" };
    certificates = certificates || [await RTCPeerConnection.generateCertificate(algorithm)];
    if (current.isCancelled)
      return;
    const created = new RTCPeerConnection({
      iceServers: settings.stun ? [{ urls: settings.stun }] : [],
      certificates,
    });
    peer = created;
    const loseThis = () => peer === created && lose();
    created.onconnectionstatechange = () => {
      if (created.connectionState === "failed" && isOpen)
        loseThis();
    };
    // Both sides only use the one that they have agreed on.
    created.ondatachannel = loseThis;
    channel = created.createDataChannel("room", { negotiated: true, id: settings.channel });
    channel.binaryType = "arraybuffer";
    channel.onopen = () => {
      isOpen = true;
      clearInterval(retry);
      onEvent("opened");
    };
    channel.onclose = loseThis;
    channel.onmessage = (event) =>
      event.data instanceof ArrayBuffer ? onEvent("received", new Uint8Array(event.data)) : loseThis();

    if (settings.isHost) {
      await created.setLocalDescription(await created.createOffer());
    } else {
      await connectToRemote(created);
      await created.setLocalDescription(await created.createAnswer());
    }
    await gathered(created);
    if (peer === created)
      onEvent("described", created.localDescription.sdp);
  }

  let attempt = {};
  return {
    start() {
      this.close();
      const current = attempt = {};
      begin(current).catch(() => {
        if (attempt === current) {
          end();
          onEvent("failed");
        }
      });
    },
    setRemote(sdp) {
      remote = sdp;
      if (settings.isHost && peer && peer.signalingState === "have-local-offer")
        connectToRemote(peer).catch(() => {});
    },
    // False if too much is waiting already.
    send(bytes) {
      if (!isOpen || channel.readyState !== "open")
        return true; // "closed" follows.
      if (channel.bufferedAmount + bytes.length > settings.largestBacklog) {
        // By then, the link may have started again.
        const current = peer;
        setTimeout(() => peer === current && lose());
        return false;
      }
      channel.send(bytes);
      return true;
    },
    close() {
      attempt.isCancelled = true;
      attempt = {};
      end();
    },
  };
};
