"use strict";
const el = id => document.getElementById(id);
let csrf = "";
const code = location.hash.slice(1).toUpperCase();
if (/^[A-Z2-9]{8}$/.test(code)) el("code").value = code;
async function request(url, body) {
  const response = await fetch(url, {method:body ? "POST" : "GET", credentials:"same-origin",
    headers:body ? {"Content-Type":"application/json", "X-CSRF-Token":csrf} : {},
    body:body ? JSON.stringify(body) : undefined});
  const data = await response.json();
  if (!response.ok) throw new Error(data.error || "Request failed");
  return data;
}
async function refresh() {
  csrf = ""; el("approve").disabled = true;
  try {
    const me = await request("/api/me"); csrf = me.csrf_token;
    el("account").textContent = "Adding this console to " + me.display_name;
    el("login").hidden = true; el("approve").disabled = false;
  } catch (_) { el("login").hidden = false; el("account").textContent = "Sign in to approve your console."; }
}
el("login").addEventListener("submit", async event => {
  event.preventDefault();
  try { await request("/api/login", {display_name:el("name").value, password:el("password").value}); el("password").value = ""; await refresh(); }
  catch (error) { el("message").textContent = error.message; }
});
el("refresh").addEventListener("click", refresh);
el("approval").addEventListener("submit", async event => {
  event.preventDefault(); if (!csrf || !el("confirm").checked) return;
  el("approve").disabled = true;
  try {
    await request("/api/device-pairing/approve", {code:el("code").value, confirm:true});
    el("message").textContent = "Approved. Your console will finish setup automatically.";
    el("approval").hidden = true;
  } catch (error) { el("message").textContent = error.message; el("approve").disabled = false; }
});
refresh();
