/**
 * Google Apps Script Web App for the ESP32 CYD calendar display.
 *
 * Deploy:
 *   1. Open https://script.google.com -> New project, paste this file.
 *   2. Change SECRET below to a long random string.
 *   3. (optional) Set CAL_ID to a specific calendar id; '' = primary calendar.
 *   4. Deploy -> New deployment -> type "Web app".
 *        Execute as:  Me
 *        Who has access:  Anyone
 *   5. Copy the /exec URL into secrets.h as GAS_URL, and put the same SECRET
 *      string into secrets.h as GAS_TOKEN.
 *
 * Test in a browser:
 *   <EXEC_URL>?token=<SECRET>&date=2026-06-15
 *
 * Response shape:
 *   { "date": "2026-06-15",
 *     "events": [
 *       { "title": "...", "start": 1750000000000, "end": 1750003600000,
 *         "allDay": false, "location": "...", "description": "..." }, ... ] }
 */

const SECRET = 'CHANGE_ME';   // must equal GAS_TOKEN in secrets.h
const CAL_ID = '';            // '' = default (primary) calendar

function doGet(e) {
  if (!e || !e.parameter || e.parameter.token !== SECRET) {
    return json_({ error: 'unauthorized' });
  }

  const cal = CAL_ID ? CalendarApp.getCalendarById(CAL_ID)
                     : CalendarApp.getDefaultCalendar();
  if (!cal) {
    return json_({ error: 'calendar_not_found' });
  }

  // date=YYYY-MM-DD interpreted in the script's timezone; default = today.
  const tz = Session.getScriptTimeZone();
  let day;
  if (e.parameter.date) {
    const p = e.parameter.date.split('-');
    day = new Date(Number(p[0]), Number(p[1]) - 1, Number(p[2]));
  } else {
    day = new Date();
  }

  const events = cal.getEventsForDay(day).map(function (ev) {
    return {
      title: ev.getTitle(),
      start: ev.getStartTime().getTime(),   // epoch milliseconds (UTC)
      end: ev.getEndTime().getTime(),
      allDay: ev.isAllDayEvent(),
      location: ev.getLocation(),
      description: ev.getDescription()
    };
  });

  // Sort by start time so the device doesn't have to.
  events.sort(function (a, b) { return a.start - b.start; });

  return json_({
    date: Utilities.formatDate(day, tz, 'yyyy-MM-dd'),
    events: events
  });
}

function json_(obj) {
  return ContentService
    .createTextOutput(JSON.stringify(obj))
    .setMimeType(ContentService.MimeType.JSON);
}
