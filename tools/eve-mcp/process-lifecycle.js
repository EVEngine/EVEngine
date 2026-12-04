'use strict';

// `killed` only means a signal was sent. Wait for exit before relinquishing
// ownership; a child may ignore SIGTERM and still need the escalation timer.
function stopChild(proc, graceMs = 2000) {
  if (!proc || proc.exitCode !== null || proc.signalCode !== null) return Promise.resolve();
  return new Promise((resolve, reject) => {
    const finish = (error) => {
      clearTimeout(timer);
      proc.removeListener('exit', exited);
      proc.removeListener('error', failed);
      if (error) reject(error);
      else resolve();
    };
    const exited = () => finish();
    const failed = (error) => finish(error);
    const signal = (name) => {
      try {
        if (!proc.kill(name)) finish(new Error(`Cannot send ${name} to owned engine process`));
      } catch (error) {
        finish(error);
      }
    };
    const timer = setTimeout(() => signal('SIGKILL'), graceMs);
    proc.once('exit', exited);
    proc.once('error', failed);
    signal('SIGTERM');
  });
}

module.exports = { stopChild };
