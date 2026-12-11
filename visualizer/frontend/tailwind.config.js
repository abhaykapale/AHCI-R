import forms from '@tailwindcss/forms';

/** @type {import('tailwindcss').Config} */
export default {
  content: ['./index.html', './src/**/*.{ts,tsx}'],
  theme: {
    extend: {
      colors: {
        shell: '#20262d',
        panel: '#f7f8f9',
        line: '#cbd2d9',
        ink: '#18212a',
        muted: '#62717f',
        signal: '#087f8c',
        warning: '#b56613',
        danger: '#b43a3a',
      },
      borderRadius: {
        tech: '3px',
      },
      fontFamily: {
        sans: ['Inter', 'Segoe UI', 'Arial', 'sans-serif'],
        mono: ['IBM Plex Mono', 'Cascadia Mono', 'Consolas', 'monospace'],
      },
    },
  },
  plugins: [forms],
};
