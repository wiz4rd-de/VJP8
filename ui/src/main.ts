import { mount } from 'svelte';
import './theme.css';
import './fonts/fonts.css';
import './global.css';
import App from './App.svelte';
import type { Host } from './bridge';
import { desktopHost } from './desktop/host.svelte';

// The desktop editor (JUCE WebBrowserComponent) provides window.__JUCE__; the web page does not.
const desktop: Host | null = desktopHost();
mount(App, { target: document.getElementById('app')!, props: { desktop } });
