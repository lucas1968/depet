import {read,output,pack} from './build.mjs';
// Keep the production bundle unmodified. A test fixture prepended to each frame
// supplies synthetic storage and observes error events before the app starts.
output('browser-check.html',read('tests/browser-check.html')
  .replace('/* DOCUMENT */',()=>JSON.stringify(pack()).replaceAll('<','\\u003c')));
