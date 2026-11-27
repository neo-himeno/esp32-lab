// ラット給餌器 Web 画面
// MQTT over WebSocket で給餌器と通信する（design.md 5.2 / 6）
"use strict";

const SETTINGS_KEY = "ratfeeder.settings";
const FEED_TIMEOUT_MS = 30000;
const CMD_TIMEOUT_MS = 10000;
const MAX_SCHEDULES = 6;

const $ = (sel) => document.querySelector(sel);

const SOURCE_JA = { button: "ボタン", override: "ボタン長押し", timer: "タイマー", remote: "リモート", serial: "シリアル" };
const RESULT_JA = { ok: "給餌", rejected: "拒否", skipped: "スキップ", failed: "失敗", accepted: "開始" };
const REASON_JA = {
  daily_limit: "今日の上限回数に達しています",
  min_interval: "前回の給餌から時間が経っていません",
  invalid_amount: "量の指定が正しくありません",
  busy: "給餌中です",
  time_not_synced: "給餌器の時刻が未設定です",
  late: "予定時刻から遅れて起動しました",
};

let client = null;
let settings = loadSettings();
let state = null;
let online = false;
const pending = new Map(); // コマンド id → { onEvent, timer }
let schedDirty = false;

// ---------------- 設定の保存 ----------------

function loadSettings() {
  try {
    return JSON.parse(localStorage.getItem(SETTINGS_KEY)) || null;
  } catch {
    return null;
  }
}

function saveSettings(s) {
  try {
    localStorage.setItem(SETTINGS_KEY, JSON.stringify(s));
  } catch {
    /* プライベートブラウズなどで保存できない場合は、このページを開いている間だけ有効 */
  }
}

// ---------------- MQTT ----------------

const base = () => `ratfeeder/v1/${settings.deviceId}/`;

function newId() {
  if (crypto.randomUUID) return crypto.randomUUID();
  return Date.now().toString(36) + Math.random().toString(36).slice(2, 10);
}

function connect() {
  if (client) {
    client.end(true);
    client = null;
  }
  online = false;
  state = null;
  render();
  if (!settings) {
    setConn("未設定", "pill-off");
    showTab("settings");
    return;
  }
  const url = `${settings.tls ? "wss" : "ws"}://${settings.host}:${settings.port}/mqtt`;
  setConn("接続中…", "pill-warn");
  client = mqtt.connect(url, {
    username: settings.username,
    password: settings.password,
    clientId: `web-${newId().slice(0, 8)}`,
    reconnectPeriod: 5000,
    connectTimeout: 10000,
    clean: true,
  });

  client.on("connect", () => {
    client.subscribe([base() + "state", base() + "event", base() + "log", base() + "online"], { qos: 1 });
    setConn(online ? "オンライン" : "給餌器を確認中…", online ? "pill-on" : "pill-warn");
  });
  client.on("reconnect", () => setConn("再接続中…", "pill-warn"));
  client.on("close", () => setConn("切断", "pill-off"));
  client.on("error", (err) => {
    setConn("接続エラー", "pill-off");
    console.error(err);
    if (String(err && err.message).includes("Not authorized")) {
      setStatus("#feed-status", "接続できません: ユーザー名かパスワードが違います（設定タブ）", "ng");
    }
  });
  client.on("message", onMessage);
}

function onMessage(topic, payload) {
  const sub = topic.slice(base().length);
  const text = payload.toString();
  if (sub === "online") {
    online = text === "online";
    setConn(online ? "オンライン" : "給餌器オフライン", online ? "pill-on" : "pill-off");
    render();
    return;
  }
  let msg;
  try {
    msg = JSON.parse(text);
  } catch {
    return;
  }
  if (sub === "state") {
    state = msg;
    render();
  } else if (sub === "event") {
    if (msg.id && pending.has(msg.id)) pending.get(msg.id).onEvent(msg);
  } else if (sub === "log") {
    renderLog(msg.entries || []);
  }
}

// コマンドを送り、同じ id のイベントを待つ
function send(cmd, body, { onEvent, timeoutMs = CMD_TIMEOUT_MS, onTimeout } = {}) {
  if (!client || !client.connected) return false;
  const id = newId();
  if (onEvent) {
    const timer = setTimeout(() => {
      pending.delete(id);
      if (onTimeout) onTimeout();
    }, timeoutMs);
    pending.set(id, {
      timer,
      onEvent: (ev) => {
        const done = onEvent(ev);
        if (done !== false) {
          clearTimeout(timer);
          pending.delete(id);
        }
      },
    });
  }
  client.publish(base() + "cmd/" + cmd, JSON.stringify({ id, ...body }), { qos: 1 });
  return true;
}

// ---------------- 表示 ----------------

function setConn(text, cls) {
  const el = $("#conn");
  el.textContent = text;
  el.className = "pill " + cls;
}

function setStatus(sel, text, cls = "") {
  const el = $(sel);
  el.textContent = text;
  el.className = "status " + cls;
}

const fmtTime = (epoch) =>
  new Date(epoch * 1000).toLocaleTimeString("ja-JP", { hour: "2-digit", minute: "2-digit", timeZone: "Asia/Tokyo" });

function fmtDateTime(epoch) {
  if (!epoch) return "時刻不明";
  return new Date(epoch * 1000).toLocaleString("ja-JP", {
    month: "numeric", day: "numeric", hour: "2-digit", minute: "2-digit", timeZone: "Asia/Tokyo",
  });
}

function fmtRelative(epoch) {
  const diff = Math.round((epoch * 1000 - Date.now()) / 60000);
  const abs = Math.abs(diff);
  if (abs < 1) return "たった今";
  const s = abs < 60 ? `${abs}分` : `${Math.floor(abs / 60)}時間${abs % 60 ? (abs % 60) + "分" : ""}`;
  return diff >= 0 ? `あと${s}` : `${s}前`;
}

function setStat(sel, main, sub) {
  const dd = $(sel);
  dd.textContent = main;
  if (sub) {
    const s = document.createElement("small");
    s.textContent = sub;
    dd.appendChild(s);
  }
}

function grams(portions) {
  const g = state && state.gramsPerCompartment;
  return g ? `（約${(portions * g).toFixed(1)}g）` : "";
}

function render() {
  const ready = !!(client && client.connected && online && state);
  $("#feed-btn").disabled = !ready || (state && state.busy);
  $("#cfg-save").disabled = !ready;
  $("#sched-save").disabled = !ready || !schedDirty;

  if (!state) {
    ["#s-next", "#s-today", "#s-last", "#s-allowed"].forEach((s) => ($(s).textContent = "—"));
    $("#s-device").textContent = "";
    return;
  }

  setStat("#s-next", state.nextFeed ? fmtTime(state.nextFeed) : "なし", state.nextFeed ? fmtRelative(state.nextFeed) : "");
  setStat("#s-today", `${state.feedsToday} / ${state.maxPerDay} 回`, "");
  setStat("#s-last", state.lastFeed ? fmtTime(state.lastFeed) : "なし", state.lastFeed ? fmtRelative(state.lastFeed) : "");
  const now = Date.now() / 1000;
  $("#s-allowed").textContent =
    state.feedsToday >= state.maxPerDay ? "明日" :
    state.nextAllowed && state.nextAllowed > now ? fmtTime(state.nextAllowed) : "今すぐ可";

  // 量の選択肢
  const sel = $("#portions");
  const current = Number(sel.value) || state.defaultPortion;
  const max = Math.min(state.maxPortions || 24, 16);
  if (sel.options.length !== max || sel.dataset.g !== String(state.gramsPerCompartment)) {
    sel.innerHTML = "";
    for (let i = 1; i <= max; i++) sel.add(new Option(`${i} 区画${grams(i)}`, i));
    sel.dataset.g = String(state.gramsPerCompartment);
  }
  sel.value = String(current);

  $("#s-device").textContent =
    `fw ${state.fw}・Wi-Fi ${state.rssi}dBm・${state.timeSynced ? "時刻OK" : "時刻未設定"}・稼働 ${Math.floor(state.uptime / 3600)}時間`;

  if (!schedDirty) renderSchedule(state.schedules || []);
  fillConfigForm();
}

// ---------------- 給餌 ----------------

function onFeedClick() {
  const portions = Number($("#portions").value);
  if (!confirm(`${portions} 区画${grams(portions)} 給餌します。よろしいですか？`)) return;
  $("#feed-btn").disabled = true;
  setStatus("#feed-status", "送信中…", "wait");
  const sent = send("feed", { portions }, {
    timeoutMs: FEED_TIMEOUT_MS,
    onEvent: (ev) => {
      if (ev.result === "accepted") {
        setStatus("#feed-status", "給餌中…", "wait");
        return false; // ok が来るまで待つ
      }
      if (ev.result === "ok") setStatus("#feed-status", `✓ 給餌しました（${ev.portions} 区画）`, "ok");
      else setStatus("#feed-status", `給餌しませんでした: ${reasonText(ev)}`, "ng");
      render();
    },
    onTimeout: () => {
      setStatus("#feed-status", "応答がありません。給餌器の電源と Wi-Fi を確認してください", "ng");
      render();
    },
  });
  if (!sent) setStatus("#feed-status", "未接続です", "ng");
}

function reasonText(ev) {
  let t = REASON_JA[ev.reason] || ev.reason || "不明なエラー";
  if (ev.reason === "min_interval" && ev.retryAfter) t += `（あと${Math.ceil(ev.retryAfter / 60)}分）`;
  return t;
}

// ---------------- タイマー ----------------

function renderSchedule(list) {
  const ul = $("#sched-list");
  ul.innerHTML = "";
  list.forEach((s) => ul.appendChild(schedRow(s)));
  $("#sched-add").disabled = list.length >= MAX_SCHEDULES;
  if (!list.length) ul.innerHTML = '<li class="muted">タイマーはありません</li>';
}

function schedRow(s) {
  const li = $("#sched-row").content.firstElementChild.cloneNode(true);
  li.querySelector(".s-at").value = s.at;
  const sel = li.querySelector(".s-portions");
  const max = Math.min((state && state.maxPortions) || 24, 16);
  for (let i = 1; i <= max; i++) sel.add(new Option(`${i}区画`, i));
  sel.value = String(s.portions);
  li.querySelector(".s-enabled").checked = s.enabled;
  li.querySelector(".s-del").addEventListener("click", () => {
    li.remove();
    markSchedDirty();
  });
  li.addEventListener("input", markSchedDirty);
  return li;
}

function markSchedDirty() {
  schedDirty = true;
  const n = $("#sched-list").querySelectorAll(".sched-row").length;
  $("#sched-add").disabled = n >= MAX_SCHEDULES;
  setStatus("#sched-status", "未保存の変更があります", "wait");
  render();
}

function readSchedule() {
  return [...$("#sched-list").querySelectorAll(".sched-row")].map((li) => ({
    at: li.querySelector(".s-at").value,
    portions: Number(li.querySelector(".s-portions").value),
    enabled: li.querySelector(".s-enabled").checked,
  }));
}

function onSchedAdd() {
  const ul = $("#sched-list");
  if (!ul.querySelector(".sched-row")) ul.innerHTML = "";
  ul.appendChild(schedRow({ at: "12:00", portions: (state && state.defaultPortion) || 2, enabled: true }));
  markSchedDirty();
}

function onSchedSave() {
  const schedules = readSchedule();
  if (schedules.some((s) => !/^\d{2}:\d{2}$/.test(s.at))) {
    setStatus("#sched-status", "時刻を入力してください", "ng");
    return;
  }
  setStatus("#sched-status", "保存中…", "wait");
  send("schedule", { schedules }, {
    onEvent: (ev) => {
      if (ev.ok) {
        schedDirty = false;
        setStatus("#sched-status", "✓ 保存しました", "ok");
      } else {
        setStatus("#sched-status", `保存できませんでした（${ev.error}）`, "ng");
      }
      render();
    },
    onTimeout: () => setStatus("#sched-status", "応答がありません", "ng"),
  });
}

// ---------------- ログ ----------------

function requestLog() {
  if (!send("log", { limit: 50 })) {
    $("#log-list").innerHTML = '<li class="muted">未接続です</li>';
  }
}

function renderLog(entries) {
  const ul = $("#log-list");
  ul.innerHTML = "";
  if (!entries.length) {
    ul.innerHTML = '<li class="muted">ログはまだありません</li>';
    return;
  }
  for (const e of entries) {
    const li = document.createElement("li");
    const t = document.createElement("span");
    t.className = "t";
    t.textContent = fmtDateTime(e.ts);
    const what = document.createElement("span");
    what.textContent = `${SOURCE_JA[e.source] || e.source}・${e.portions} 区画` + (e.reason ? `（${REASON_JA[e.reason] || e.reason}）` : "");
    const r = document.createElement("span");
    r.className = "r-" + e.result;
    r.textContent = RESULT_JA[e.result] || e.result;
    li.append(t, what, r);
    ul.appendChild(li);
  }
}

// ---------------- 設定 ----------------

let cfgFormTouched = false;

function fillConfigForm() {
  if (!state || cfgFormTouched) return;
  const f = $("#cfg-form");
  f.maxPerDay.value = state.maxPerDay;
  f.minIntervalMin.value = state.minIntervalMin;
  f.defaultPortion.value = state.defaultPortion;
  f.gramsPerCompartment.value = state.gramsPerCompartment || "";
}

function onCfgSubmit(e) {
  e.preventDefault();
  const f = e.target;
  const body = {
    maxPerDay: Number(f.maxPerDay.value),
    minIntervalMin: Number(f.minIntervalMin.value),
    defaultPortion: Number(f.defaultPortion.value),
    gramsPerCompartment: Number(f.gramsPerCompartment.value || 0),
  };
  setStatus("#cfg-status", "保存中…", "wait");
  send("config", body, {
    onEvent: (ev) => {
      if (ev.ok) {
        cfgFormTouched = false;
        setStatus("#cfg-status", "✓ 保存しました", "ok");
      } else {
        setStatus("#cfg-status", "範囲外の値があります", "ng");
      }
    },
    onTimeout: () => setStatus("#cfg-status", "応答がありません", "ng"),
  });
}

function fillConnForm() {
  const f = $("#conn-form");
  if (!settings) return;
  f.host.value = settings.host;
  f.port.value = settings.port;
  f.username.value = settings.username;
  f.password.value = settings.password;
  f.deviceId.value = settings.deviceId;
  f.tls.checked = settings.tls;
}

function onConnSubmit(e) {
  e.preventDefault();
  const f = e.target;
  settings = {
    host: f.host.value.trim().replace(/^(wss?|https?):\/\//, "").replace(/[:/].*$/, ""),
    port: Number(f.port.value),
    username: f.username.value.trim(),
    password: f.password.value,
    deviceId: f.deviceId.value.trim(),
    tls: f.tls.checked,
  };
  saveSettings(settings);
  connect();
  showTab("home");
}

// ---------------- タブ ----------------

function showTab(name) {
  document.querySelectorAll(".tab").forEach((t) => t.classList.toggle("active", t.id === "tab-" + name));
  document.querySelectorAll(".tabbar button").forEach((b) => b.classList.toggle("active", b.dataset.tab === name));
  if (name === "log") requestLog();
}

// ---------------- 起動 ----------------

document.querySelectorAll(".tabbar button").forEach((b) => b.addEventListener("click", () => showTab(b.dataset.tab)));
$("#feed-btn").addEventListener("click", onFeedClick);
$("#sched-add").addEventListener("click", onSchedAdd);
$("#sched-save").addEventListener("click", onSchedSave);
$("#log-reload").addEventListener("click", requestLog);
$("#cfg-form").addEventListener("submit", onCfgSubmit);
$("#cfg-form").addEventListener("input", () => (cfgFormTouched = true));
$("#conn-form").addEventListener("submit", onConnSubmit);

// 相対時刻（「あと○分」）を更新する
setInterval(render, 30000);

fillConnForm();
connect();
