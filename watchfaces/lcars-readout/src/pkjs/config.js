// Clay settings page. Keys must match messageKeys in package.json and the
// enums in src/c/lcars_theme.h.
module.exports = [
  {
    type: 'heading',
    defaultValue: 'LCARS Readout'
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Appearance' },
      {
        type: 'toggle',
        messageKey: 'DARK_MODE',
        label: 'Dark mode',
        defaultValue: false
      },
      {
        type: 'select',
        messageKey: 'ALARM_PEEK',
        label: 'Double tap for next alarm',
        // Firm is the watch's own tap detector, which costs no battery. The
        // softer two read the accelerometer directly, which wakes the
        // watchface several times a second — so that cost is opt-in.
        defaultValue: '1',
        options: [
          { label: 'Off', value: '0' },
          { label: 'Firm tap', value: '1' },
          { label: 'Medium tap', value: '2' },
          { label: 'Light tap', value: '3' }
        ]
      },
      {
        type: 'text',
        defaultValue: 'Tap the watch twice, quickly, to swap the date for your next alarm for five seconds. The taps are felt by the motion sensor, not the touchscreen, so a tap anywhere on the watch counts — the case as well as the glass.'
      },
      {
        type: 'text',
        defaultValue: 'Firm uses the watch\'s own tap detector and costs no battery, but needs a deliberate knock. Medium and Light read the motion sensor directly to catch a gentler tap, which wakes the watchface several times a second and will shorten battery life.'
      },
      {
        type: 'text',
        defaultValue: 'Touch is not used because Pebble does not yet deliver touch events to watchfaces. When it does, this will move to a double tap on the screen.'
      },
      {
        type: 'text',
        // Worth saying: the screen is reflective, so a black ground reflects
        // less of the light it depends on. Dark mode is the dimmer choice
        // outdoors, and on this display it saves no battery either.
        defaultValue: 'The light theme stays easier to read in sunlight.'
      }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Clock' },
      {
        type: 'select',
        messageKey: 'DATE_FORMAT',
        label: 'Date format',
        defaultValue: '0',
        options: [
          { label: '31.12.2026', value: '0' },
          { label: '12.31.2026', value: '1' },
          { label: '2026-12-31', value: '2' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Weather' },
      {
        type: 'select',
        messageKey: 'TEMP_UNIT',
        label: 'Temperature',
        defaultValue: '0',
        options: [
          { label: 'Celsius', value: '0' },
          { label: 'Fahrenheit', value: '1' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Vibration' },
      {
        type: 'select',
        messageKey: 'VIBE_BT',
        label: 'On lost connection',
        // Short is a 150ms custom pulse; long is the OS's own calibrated
        // short buzz. Anything much under 150ms is hard to feel at all,
        // since the motor spends tens of ms just reaching speed.
        defaultValue: '1',
        options: [
          { label: 'Off', value: '0' },
          { label: 'Short', value: '1' },
          { label: 'Long', value: '2' }
        ]
      },
      {
        type: 'toggle',
        messageKey: 'VIBE_HOURLY',
        label: 'On the hour',
        defaultValue: false
      },
      {
        type: 'text',
        defaultValue: 'Both are skipped while Quiet Time is on.'
      }
    ]
  },
  { type: 'submit', defaultValue: 'Save' }
];
