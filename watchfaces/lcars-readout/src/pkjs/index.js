// Phone-side weather fetch plus the Clay settings bridge. Open-Meteo needs no
// API key, which keeps the watchface installable without any per-user setup.

var Clay = require('pebble-clay');
var clayConfig = require('./config');
var clay = new Clay(clayConfig);

var conditions = require('./conditions');
var COND = conditions.COND;
var conditionFromWmo = conditions.conditionFromWmo;

var REFRESH_MS = 30 * 60 * 1000;
var RETRY_MS = 60 * 1000;
var MAX_RETRIES = 3;

// Temperature is converted by Open-Meteo rather than on the watch — it takes a
// unit parameter, so it is one field in the URL instead of arithmetic and a
// rounding rule in C.
function tempUnit() {
  try {
    var v = localStorage.getItem('clay-settings');
    if (v) {
      var s = JSON.parse(v);
      if (s.TEMP_UNIT === '1' || s.TEMP_UNIT === 1) return 'fahrenheit';
    }
  } catch (e) { /* fall through to the default */ }
  return 'celsius';
}

// The phone app can tell us the answer before we spend radio time asking.
// Feature-detected: the permissions model arrived in mobile app 2.0.0, and on
// anything older this is simply absent and we fall through to trying.
function permissionState(name) {
  try {
    if (Pebble.permissions && typeof Pebble.permissions.query === 'function') {
      return Pebble.permissions.query(name);
    }
  } catch (e) { /* treat an unusable probe as no answer */ }
  return null;
}

// A refusal and a failure look similar at the call site but need opposite
// handling: one is permanent until the user acts, the other is worth retrying.
function isDenial(e) {
  if (!e) return false;
  return e.name === 'NotAllowedError' ||
         e.code === 'PERMISSION_DENIED' ||
         e.message === 'PERMISSION_DENIED';
}

function send(msg) {
  Pebble.sendAppMessage(msg,
    function () { console.log('sent ' + JSON.stringify(msg)); },
    function (e) { console.log('send failed: ' + JSON.stringify(e)); });
}

// Remember the last fix. Weather does not need precision, so a stale position
// beats no weather at all when the GPS will not answer.
function rememberPosition(lat, lon) {
  try {
    localStorage.setItem('lat', String(lat));
    localStorage.setItem('lon', String(lon));
  } catch (e) { /* storage unavailable; not worth failing over */ }
}

function lastPosition() {
  try {
    var lat = parseFloat(localStorage.getItem('lat'));
    var lon = parseFloat(localStorage.getItem('lon'));
    if (!isNaN(lat) && !isNaN(lon)) return { lat: lat, lon: lon };
  } catch (e) { /* ditto */ }
  return null;
}

function fetchWeather(lat, lon, attempt) {
  function failed(why) {
    console.log('weather fetch failed: ' + why);
    if (attempt < MAX_RETRIES) {
      setTimeout(function () { fetchWeather(lat, lon, attempt + 1); }, RETRY_MS);
    } else {
      send({ CONDITION: COND.NO_NET });
    }
  }

  // No retries, and no half-hourly repeat of a request the phone will refuse.
  // A refusal stands until the user changes it, which no amount of waiting does.
  function denied(why) {
    console.log('weather fetch denied: ' + why);
    send({ CONDITION: COND.NET_DENIED });
  }

  // Ask before spending radio time on a request that will be blocked. Absent
  // on phone apps without the permissions model, in which case we just try.
  if (permissionState('Internet/api.open-meteo.com') === 'denied') {
    denied('Internet permission is off for api.open-meteo.com');
    return;
  }

  // daily needs timezone — Open-Meteo rejects the request without it. unixtime
  // keeps the values absolute, so the watch formats them with its own
  // localtime() and daylight saving takes care of itself. Two days, so the
  // readout stays right after today's sunset and after a day with no fetch.
  var url = 'https://api.open-meteo.com/v1/forecast?latitude=' + lat +
            '&longitude=' + lon + '&current=temperature_2m,weather_code,is_day' +
            '&daily=sunrise,sunset&timezone=auto&timeformat=unixtime' +
            '&forecast_days=2' +
            '&temperature_unit=' + tempUnit();

  var req = new XMLHttpRequest();
  try {
    req.open('GET', url, true);
  } catch (e) {
    // A blocked host can refuse at open() rather than on the wire.
    if (isDenial(e)) { denied('open() refused'); } else { failed('open() threw: ' + e); }
    return;
  }
  req.timeout = 20000;

  req.onload = function () {
    if (req.status !== 200) return failed('http ' + req.status);
    try {
      var parsed = JSON.parse(req.responseText);
      var current = parsed.current;
      // Above the Arctic Circle the sun may not rise or set at all, and
      // Open-Meteo returns null for those days. Much of Norway is up there, so
      // this is ordinary. Zero means "no such event"; the watch knows.
      var daily = parsed.daily || {};
      function sunAt(key, day) {
        var v = daily[key] && daily[key][day];
        return (typeof v === 'number') ? v : 0;
      }
      send({
        CONDITION: conditionFromWmo(current.weather_code),
        TEMPERATURE: Math.round(current.temperature_2m),
        // Drives the moon variants for clear and partly-cloudy.
        IS_DAY: current.is_day ? 1 : 0,
        // So the watch knows which suffix to print.
        TEMP_UNIT: tempUnit() === 'fahrenheit' ? 1 : 0,
        // Chronological: today's rise and set, then tomorrow's.
        SUN_R0: sunAt('sunrise', 0),
        SUN_S0: sunAt('sunset', 0),
        SUN_R1: sunAt('sunrise', 1),
        SUN_S1: sunAt('sunset', 1)
      });
    } catch (e) {
      failed('parse error: ' + e);
    }
  };
  req.onerror = function (e) {
    if (isDenial(e) || isDenial(req.error)) {
      denied('blocked by the Internet permission');
    } else {
      failed('network error');
    }
  };
  req.ontimeout = function () { failed('timeout'); };
  req.send();
}

function updateWeather(attempt) {
  attempt = attempt || 0;

  navigator.geolocation.getCurrentPosition(
    function (pos) {
      rememberPosition(pos.coords.latitude, pos.coords.longitude);
      fetchWeather(pos.coords.latitude, pos.coords.longitude, 0);
    },
    function (err) {
      console.log('location unavailable: ' + err.message);

      // A refusal is not a missed fix. Retrying it three times over three
      // minutes, every half hour, cannot succeed — the answer only changes
      // when the user changes it. A stale position is still worth using,
      // since the weather barely moves in half an hour.
      var refused = (err && err.code === 1) ||          // PERMISSION_DENIED
                    permissionState('Location') === 'denied';
      var last = lastPosition();

      if (last) {
        fetchWeather(last.lat, last.lon, 0);
      } else if (refused) {
        send({ CONDITION: COND.LOC_DENIED });
      } else if (attempt < MAX_RETRIES) {
        // A cold fix indoors can easily miss the first window; retrying beats
        // going quiet until the next half-hourly tick.
        setTimeout(function () { updateWeather(attempt + 1); }, RETRY_MS);
      } else {
        send({ CONDITION: COND.NO_LOCATION });
      }
    },
    // Generous: a cold GPS fix is slow, and a half-hour-old position is plenty
    // accurate for weather.
    { timeout: 30000, maximumAge: 30 * 60 * 1000 }
  );
}

// Guarded so the module can be required by the mapping test, where no Pebble
// runtime exists.
if (typeof Pebble !== 'undefined') {
  Pebble.addEventListener('ready', function () {
    updateWeather();
    // Open-Meteo updates hourly, so polling faster only costs battery.
    setInterval(function () { updateWeather(); }, REFRESH_MS);
  });

  // Clay hands the saved settings straight to the watch; refetch afterwards
  // because the temperature unit changes what we have to ask Open-Meteo for.
  Pebble.addEventListener('webviewclosed', function (e) {
    if (!e || !e.response) return;
    updateWeather();
  });
}
