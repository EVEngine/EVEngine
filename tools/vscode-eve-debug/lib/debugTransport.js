'use strict';
const net = require('node:net');

/** Wait for a DAP listener, bounding the whole operation including a stalled connect. */
function waitForPort(host, port, timeoutMs) {
  return new Promise((resolve, reject) => {
    let socket, retry, done = false;
    const deadline = setTimeout(() => finish(new Error(`Timed out waiting for DAP on ${host}:${port}`)), timeoutMs);
    function finish(error) {
      if (done) return;
      done = true;
      clearTimeout(deadline);
      clearTimeout(retry);
      socket?.destroy();
      if (error) reject(error); else resolve();
    }
    function connect() {
      if (done) return;
      try {
        socket = net.connect({ host, port }, () => finish());
        socket.once('error', () => {
          socket.destroy();
          if (!done) retry = setTimeout(connect, 100);
        });
      } catch (error) {
        finish(error);
      }
    }
    connect();
  });
}

module.exports = { waitForPort };
