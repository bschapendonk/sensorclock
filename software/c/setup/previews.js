/**
 * @file The previews of the brightness and of the light effects on the clock. The settings do not change.
 */
'use strict';

let clockHour = null; // The hour on the clock, or null.
let activeEffect = '0'; // The effect that the clock shows as a preview, or 0.
let sliderEnd = 0; // The clock shows the value of the last slider until this time.

// While a slider moves, there are many new values. Thus send only the newest value after the
// clock answers the previous message.
let nextPreview = null;
let previewActive = false;
async function preview(fields) {
  nextPreview = fields;
  if (previewActive) return;
  previewActive = true;
  while (nextPreview && link) {
    const current = nextPreview;
    nextPreview = null;
    try {
      await link.request('preview', current, { timeout: 1000 });
    } catch (error) {
      if (link) showNotice(error.message);
    }
  }
  previewActive = false;
}

/**
 * Shows the value of a slider on the clock.
 * @param {string} id
 */
function moveSlider(id) {
  const value = readField(id);
  const night = id.endsWith('night');
  sliderEnd = Date.now() + (DISPLAY_SLIDERS.includes(id) ? 5000 : 3000);
  $('shown').className = 'hint active';
  $('shown').textContent =
    `The clock shows the ${LED_SLIDERS.includes(id) ? 'lights' : 'digits'} ${night ? 'at night' : 'during the day'}`;
  if (DISPLAY_SLIDERS.includes(id)) preview({ display_brightness: value });
  else preview({ effect: activeEffect, led_brightness: value });
}

/**
 * After a slider, the clock goes back to the saved brightness. If the user changed the
 * brightness for this part of the day, continue to show the new value until the user saves
 * or discards it.
 */
function keepBrightness() {
  if (Date.now() < sliderEnd) return;
  const id = clockHour !== null && isNight(clockHour) ? 'brightness_night' : 'brightness_day';
  const changed = link && readField(id) !== saved[id];
  if (changed) preview({ display_brightness: readField(id) });
  $('shown').className = 'hint';
  $('shown').textContent = changed ? 'The clock shows your new brightness. It is not saved yet.' : '';
}

/**
 * Shows which effect is active. This function does not send a message to the clock.
 * @param {string} effect The number of the effect in preview.h, or "0".
 */
function playEffect(effect) {
  activeEffect = effect;
  for (const button of document.querySelectorAll('[data-effect]')) {
    const playing = button.dataset.effect === effect;
    button.textContent = playing ? '■ Stop' : '▶ Preview';
    button.setAttribute('aria-pressed', String(playing));
    button.parentElement.classList.toggle('playing', playing);
  }
}

/**
 * Starts the preview of an effect, or stops it if it is active.
 * @param {string} effect
 */
function toggleEffect(effect) {
  playEffect(activeEffect === effect ? '0' : effect);
  const brightness = readField('led_brightness_day');
  if (activeEffect === '0') preview({});
  // At 0, the user does not see the preview. Thus use the default brightness.
  else preview({ effect, led_brightness: brightness === '0' ? '30' : brightness });
}
