# Shadow Type

A Pebble watchface with stacked digits and a cast shadow that changes direction and length through the local day.

Choose the watch’s clock format, force 12 or 24 hours, pick a date format or hide the date, and select a palette. Monochrome watches use a hatched shadow in light or dark mode. The clock and shadow work offline.

## Build

From the project root, run the commands below with the Pebble SDK installed.

```sh
cd watchface
npm ci
pebble build
```

The installable bundle is written to `watchface/build/watchface.pbw`.
