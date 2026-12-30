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
        type: 'select',
        messageKey: 'PALETTE',
        label: 'Colour palette',
        // Order must match the Palette enum in src/c/lcars_theme.h.
        defaultValue: '0',
        // Ship classes rather than series names: a class is descriptive and
        // does not borrow a title outright. The colour is kept in the label
        // because the name alone does not tell you what you are picking.
        options: [
          { label: 'Galaxy Class (gold)', value: '0' },
          { label: 'Intrepid Class (blue)', value: '1' },
          { label: 'Cardassian (ochre)', value: '2' },
          { label: 'Red Alert (red)', value: '3' },
          { label: 'Emergency Power (grey)', value: '4' }
        ]
      },
      {
        type: 'toggle',
        messageKey: 'DARK_MODE',
        label: 'Dark mode',
        defaultValue: false
      },
      {
        type: 'toggle',
        messageKey: 'ALARM_PEEK',
        label: 'Flick twice for next alarm',
        defaultValue: true
      },
      {
        type: 'toggle',
        messageKey: 'SUN_PEEK',
        label: 'Flick twice for sun times',
        defaultValue: true
      },
      {
        type: 'text',
        // One gesture, two halves. Said once here rather than twice above, so
        // the panel does not repeat itself for each toggle.
        defaultValue: 'Flick your wrist twice, quickly. For five seconds the date shows your next alarm, and the sensor row shows sunrise and sunset. Each half can be turned off on its own.'
      },
      {
        type: 'toggle',
        messageKey: 'LOOK_LIGHT',
        label: 'Light up when you look',
        defaultValue: false
      },
      {
        type: 'select',
        messageKey: 'LOOK_SENS',
        label: 'Sensitivity',
        // Order must match LookGate in src/c/look_gate.h: 0 is the most
        // willing to fire. The labels say that plainly rather than describing
        // the manner, which is what 'Prompt/Steady/Firm' did.
        defaultValue: '1',
        options: [
          { label: 'High', value: '0' },
          { label: 'Medium', value: '1' },
          { label: 'Low', value: '2' }
        ]
      },
      {
        type: 'text',
        defaultValue: 'High lights the moment your wrist reaches the right angle, which can catch an arm on its way somewhere else. Medium and Low want the angle held, and held squarer on, so they light a moment later.'
      },
      {
        type: 'text',
        // The one setting here with a real battery cost, so it says so plainly
        // and starts off. The library's own figure is 2.6 wake-ups a second.
        defaultValue: 'Lights the screen when you raise your wrist to read the watch. This is not the watch\'s own motion backlight under Settings, which needs a shake and is set separately — leave that as you like it. This keeps the motion sensor running, which uses more battery than anything else here, so it is off to start with. It stays dark during Quiet Time and sleep.'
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
        // Stardate by default: the banner above the field says STARDATE, and
        // this is the one format that makes that true.
        defaultValue: '3',
        // The others show the pattern, not a sample date — the point is the
        // shape of the format, not an example to decode.
        options: [
          { label: 'Stardate', value: '3' },
          { label: 'DD.MM.YYYY', value: '0' },
          { label: 'MM.DD.YYYY', value: '1' },
          { label: 'YYYY-MM-DD', value: '2' }
        ]
      },
      {
        type: 'text',
        // Without this the field is just digits. Every stardate convention is
        // somebody's invention, so say which one this is and work an example
        // through — the reader cannot infer it from one sample.
        defaultValue: 'Stardate reads YYDDD.T: the year, the day of the year, and tenths of the day elapsed. So 26364.2 is day 364 of 2026, a fifth of the way through.'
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
