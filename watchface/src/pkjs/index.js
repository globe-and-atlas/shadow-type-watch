var Clay = require('@rebble/clay');
function options(labels) {
  return labels.map(function(label, index) { return {label: label, value: String(index)}; });
}
var clay = new Clay([
  {type: 'heading', defaultValue: 'Shadow Type'},
  {type: 'select', messageKey: 'TimeFormat', label: 'Clock format', defaultValue: '0',
   options: options(['Watch default', '12 hour', '24 hour'])},
  {type: 'select', messageKey: 'DateFormat', label: 'Date', defaultValue: '1',
   options: options(['Off', 'Weekday and month', 'YYYY-MM-DD', 'MM/DD/YYYY', 'DD/MM/YYYY'])},
  {type: 'select', messageKey: 'Palette', label: 'Palette', defaultValue: '0',
   options: options(['Sunprint', 'Glacier', 'Ink', 'Night'])},
  {type: 'select', messageKey: 'ShadowMode', label: 'Shadow', defaultValue: '0',
   options: options(['Clock', 'Sun (uses phone location)'])},
  {type: 'submit', defaultValue: 'Save'}
], null, {autoHandleEvents: false});

var lastAttempt = 0;
function isSunMode() {
  try {
    return String((JSON.parse(localStorage.getItem('clay-settings')) || {}).ShadowMode) === '1';
  } catch (error) {
    return false;
  }
}

function refreshLocation() {
  if (!isSunMode() || typeof navigator === 'undefined' || !navigator.geolocation ||
      Date.now() - lastAttempt < 60000) return;
  lastAttempt = Date.now();
  navigator.geolocation.getCurrentPosition(function(position) {
    if (!isSunMode()) return;
    Pebble.sendAppMessage({
      SolarLat: Math.round(position.coords.latitude * 10000),
      SolarLon: Math.round(position.coords.longitude * 10000)
    });
  }, function() {}, {timeout: 12000, maximumAge: 3600000, enableHighAccuracy: false});
}

Pebble.addEventListener('ready', function() {
  refreshLocation();
  setInterval(refreshLocation, 3600000);
});
Pebble.addEventListener('showConfiguration', function() { Pebble.openURL(clay.generateUrl()); });
Pebble.addEventListener('webviewclosed', function(event) {
  if (!event.response || event.response === 'CANCELLED') return;
  var settings;
  try {
    settings = clay.getSettings(event.response);
  } catch (error) {
    return;
  }
  Pebble.sendAppMessage(settings, refreshLocation);
});
