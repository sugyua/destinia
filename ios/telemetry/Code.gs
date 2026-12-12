// Set Script Properties: DESTINIA_TOKEN (random 32+ chars) and DESTINIA_FOLDER_ID.
// Deploy as web app: execute as owner, access Anyone. Token is required in body.
// Do not store the token in source control or publicly share the report folder.
function doPost(e) {
  const reply = (ok) => ContentService.createTextOutput(JSON.stringify(ok ? {ok, diagnostics_schema: 2} : {ok})).setMimeType(ContentService.MimeType.JSON);
  try {
    const props = PropertiesService.getScriptProperties();
    const token = props.getProperty("DESTINIA_TOKEN");
    const folderId = props.getProperty("DESTINIA_FOLDER_ID");
    if (!token || token.length < 32 || !folderId || !e.postData || e.postData.contents.length > 100000) return reply(false);
    const p = JSON.parse(e.postData.contents);
    if (p.token !== token || !Array.isArray(p.samples) || !p.samples.length || p.samples.length > 120) return reply(false);
    if (!/^[a-fA-F0-9-]{36}$/.test(p.session || "") || !/^[a-fA-F0-9-]{36}$/.test(p.batch || "")) return reply(false);
    if (!/^\d+\.\d+\.\d+$/.test(p.version || "") || !Number.isInteger(p.build)) return reply(false);
    const keys = ["frame","profiled_frames","measured_frames","work_over_budget_frames","prep_peak_ms","fps","arm_avg_ms","arm_peak_ms","prep_ms","frame_avg_ms","frame_peak_ms","timer_late_peak_ms","guest_delay_ms","slow_total","thermal","ram_mib","ui_drops","ui_delay_ms","measured_arm_ms","measured_prep_ms","previous_gap_ms","timer_late_ms","active_ms","phase","severity","checkpoint_pc","previous_guest_delay_ms","uptime_s","low_power","profiled"];
    const samples = p.samples.map(s => {
      const kind = ["stall", "slow_frame"].includes(s.kind) ? s.kind : "sample";
      const row = {kind};
      keys.forEach(k => { if (typeof s[k] === "boolean" || (typeof s[k] === "number" && Number.isFinite(s[k]))) row[k]=s[k]; });
      return row;
    });
    const lock = LockService.getScriptLock();
    if (!lock.tryLock(3000)) return reply(false);
    try {
      const folder = DriveApp.getFolderById(folderId);
      const name = "Destinia-b" + p.build + "-" + p.batch + ".json";
      if (!folder.getFilesByName(name).hasNext()) folder.createFile(name, JSON.stringify({received_at:new Date().toISOString(),version:p.version,build:p.build,session:p.session,batch:p.batch,samples},null,2),MimeType.PLAIN_TEXT);
      return reply(true);
    } finally { lock.releaseLock(); }
  } catch (_) { return reply(false); }
}
