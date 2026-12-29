"use strict";

// SQLite is compiled in Wasm; IndexedDB owns durable, versioned snapshots.
// One readwrite transaction performs compare-and-swap and replacement, so
// independent tabs cannot silently overwrite a more recent committed state.
function createLadybyteStorage(provider = () => globalThis.indexedDB) {
  const maxBytes = 64 * 1024 * 1024;
  const failure = (code, message) => Object.assign(new Error(message), {storageCode: code});
  const mapError = error => error?.storageCode ? error :
    failure(error?.name === "QuotaExceededError" ? 3 : 1, String(error ?? "IndexedDB unavailable"));
  function connect() {
    return new Promise((resolve, reject) => {
      let request;
      try {
        const db = provider();
        if (!db) throw failure(1, "IndexedDB unavailable");
        request = db.open("ladybyte-user-storage-v1", 1);
      } catch (error) { reject(mapError(error)); return; }
      let blocked = false;
      request.onupgradeneeded = () => {
        if (!request.result.objectStoreNames.contains("databases"))
          request.result.createObjectStore("databases");
      };
      request.onblocked = () => { blocked = true; reject(failure(1, "Storage upgrade blocked")); };
      request.onerror = () => reject(mapError(request.error));
      request.onsuccess = () => {
        if (blocked) { request.result.close(); return; }
        resolve(request.result);
      };
    });
  }
  function validate(record) {
    if (record === undefined) return {revision: 0, bytes: new Uint8Array()};
    if (!Number.isSafeInteger(record.revision) || record.revision <= 0 ||
        !(record.bytes instanceof Uint8Array))
      throw failure(4, "Invalid stored database record");
    if (record.bytes.byteLength > maxBytes) throw failure(5, "Stored database exceeds size limit");
    return record;
  }
  async function transaction(mode, action) {
    const db = await connect();
    try {
      return await new Promise((resolve, reject) => {
        let tx;
        try { tx = db.transaction("databases", mode); }
        catch (error) { reject(mapError(error)); return; }
        let result, reason;
        tx.oncomplete = () => resolve(result);
        tx.onabort = () => reject(mapError(reason ?? tx.error));
        tx.onerror = () => { reason ??= tx.error; };
        const finish = value => { result = value; };
        const abort = error => {
          reason = error;
          try { tx.abort(); } catch (_) { reject(mapError(reason)); }
        };
        try { action(tx.objectStore("databases"), finish, abort); }
        catch (error) { abort(error); }
      });
    } finally { db.close(); }
  }
  return {
    read(key) {
      return transaction("readonly", (store, finish, abort) => {
        const get = store.get(key);
        get.onsuccess = () => {
          try { finish(validate(get.result)); } catch (error) { abort(error); }
        };
      });
    },
    write(key, expected, bytes) {
      if (!(bytes instanceof Uint8Array) || bytes.byteLength > maxBytes)
        return Promise.reject(failure(5, "Database exceeds snapshot size limit"));
      return transaction("readwrite", (store, finish, abort) => {
        const get = store.get(key);
        get.onsuccess = () => {
          try {
            const previous = validate(get.result);
            if (previous.revision !== expected)
              throw failure(2, "Database was changed by another connection");
            const revision = previous.revision + 1;
            if (!Number.isSafeInteger(revision)) throw failure(4, "Invalid next revision");
            store.put({revision, bytes}, key);
            finish(revision);
          } catch (error) { abort(error); }
        };
      });
    }
  };
}
