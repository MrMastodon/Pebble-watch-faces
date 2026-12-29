// Exercises the permission-refusal paths in src/pkjs/index.js on the host.
//
// The emulator cannot reach these: pypkjs has no permissions model, so a
// refusal never happens there. The point under test is not the message that
// gets sent but what does NOT happen — a refusal must not schedule retries,
// because the answer cannot change until the user changes it.
//
//     node tools/test_permissions.js

var fs = require('fs');
var path = require('path');

var SRC = path.join(__dirname, '..', 'src', 'pkjs', 'index.js');
var COND = require('../src/pkjs/conditions.js').COND;

var failures = 0;
function check(name, got, want) {
  if (JSON.stringify(got) !== JSON.stringify(want)) {
    console.log('  FAIL ' + name + ': got ' + JSON.stringify(got) +
                ', wanted ' + JSON.stringify(want));
    failures++;
  }
}

// Load index.js with Clay and the Pebble runtime stubbed out. Clay needs a
// config page that only exists after an SDK build, so it is replaced wholesale.
function load(env) {
  var code = fs.readFileSync(SRC, 'utf8');
  var sandbox = {
    console: { log: function () {} },
    setTimeout: env.setTimeout,
    setInterval: function () {},
    localStorage: env.localStorage,
    navigator: env.navigator,
    XMLHttpRequest: env.XMLHttpRequest,
    Pebble: env.Pebble,
    require: function (m) {
      // index.js requires these relative to itself, not to this test.
      if (m === 'pebble-clay') return function () {};
      if (m === './config') return [];
      if (m === './conditions') return require('../src/pkjs/conditions.js');
      return require(m);
    },
    module: { exports: {} }
  };
  var names = Object.keys(sandbox);
  var fn = new Function(names.join(','), code + '\n;return { updateWeather: updateWeather };');
  return fn.apply(null, names.map(function (n) { return sandbox[n]; }));
}

function env(opts) {
  var e = {
    sent: [], timers: 0, opened: 0,
    setTimeout: function () { e.timers++; },
    setInterval: function () {},
    localStorage: { getItem: function () { return null; }, setItem: function () {} },
    navigator: {
      geolocation: {
        getCurrentPosition: function (ok, err) {
          if (opts.position) { ok({ coords: opts.position }); }
          else { err(opts.geoError); }
        }
      }
    },
    XMLHttpRequest: function () {
      var self = this;
      this.open = function () {
        e.opened++;
        if (opts.openThrows) { var x = new Error('blocked'); x.name = 'NotAllowedError'; throw x; }
      };
      this.send = function () {
        if (opts.onerror) { self.onerror(opts.onerror); }
      };
    },
    // index.js registers its ready/webviewclosed handlers at load time, so the
    // stub needs addEventListener even though this test drives updateWeather
    // directly.
    Pebble: {
      addEventListener: function () {},
      permissions: opts.permissions
        ? { query: function (n) { return opts.permissions[n] || 'granted'; } }
        : undefined
    }
  };
  e.XMLHttpRequest.prototype = {};
  return e;
}

function run(name, opts, expect) {
  var e = env(opts);
  var sentCond = null;
  e.Pebble.sendAppMessage = function (m) { sentCond = m.CONDITION; };
  var mod = load(e);
  mod.updateWeather();
  check(name + ' / condition', sentCond, expect.cond);
  check(name + ' / retries scheduled', e.timers, expect.timers);
}

console.log('permission refusal paths:');

// Location refused: report at once, schedule nothing.
run('location denied (geolocation code 1)',
    { geoError: { code: 1, message: 'denied' } },
    { cond: COND.LOC_DENIED, timers: 0 });

// Location refused per the phone app's own answer, even without code 1.
run('location denied (permissions.query)',
    { geoError: { code: 2, message: 'unavailable' },
      permissions: { Location: 'denied' } },
    { cond: COND.LOC_DENIED, timers: 0 });

// Not refused, merely no fix yet: this one SHOULD retry.
run('no fix yet (code 2)',
    { geoError: { code: 2, message: 'unavailable' } },
    { cond: null, timers: 1 });

// Internet refused, known up front: never even opens the request.
var e = env({ position: { latitude: 59.9, longitude: 10.7 },
              permissions: { 'Internet/api.open-meteo.com': 'denied' } });
var cond = null;
e.Pebble.sendAppMessage = function (m) { cond = m.CONDITION; };
load(e).updateWeather();
check('internet denied / condition', cond, COND.NET_DENIED);
check('internet denied / retries scheduled', e.timers, 0);
check('internet denied / request opened', e.opened, 0);

// Internet refused at the wire, with no permissions API to ask first.
run('internet denied (NotAllowedError on send)',
    { position: { latitude: 59.9, longitude: 10.7 },
      onerror: { name: 'NotAllowedError' } },
    { cond: COND.NET_DENIED, timers: 0 });

// A plain network error is not a refusal: it SHOULD retry.
run('plain network error',
    { position: { latitude: 59.9, longitude: 10.7 },
      onerror: { name: 'NetworkError' } },
    { cond: null, timers: 1 });

if (failures === 0) { console.log('ok: 6 refusal/failure paths'); process.exit(0); }
console.log(failures + ' failure(s)'); process.exit(1);
