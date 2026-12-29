/**
 * @file The light and the dark theme. "Auto" uses the setting of the computer.
 */
'use strict';

const darkQuery = matchMedia('(prefers-color-scheme: dark)');
let theme = 'auto';
try {
  theme = localStorage.getItem('theme') || 'auto';
} catch {
  /* The browser does not permit storage. */
}
/** Uses the selected theme and shows which button is active. */
function showTheme() {
  document.documentElement.dataset.theme = theme === 'auto' ? (darkQuery.matches ? 'dark' : 'light') : theme;
  for (const button of document.querySelectorAll('[data-theme-choice]'))
    button.setAttribute('aria-pressed', String(button.dataset.themeChoice === theme));
}
darkQuery.addEventListener('change', showTheme);
for (const button of document.querySelectorAll('[data-theme-choice]'))
  button.onclick = () => {
    theme = button.dataset.themeChoice;
    try {
      localStorage.setItem('theme', theme);
    } catch {
      /* The page uses the theme only now. */
    }
    showTheme();
  };
showTheme();
