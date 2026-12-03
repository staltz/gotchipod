import { run } from './lib.js';
import './bake_fonts.js';
import './bake_icons.js';
import './bake_room.js';
import './bake_pets.js';
import './bake_pet_views.js';
import './bake_pet_extras.js';
import './bake_games.js';
import './bake_patterns.js';
import './bake_wear.js';

run().catch((e) => { console.log('BAKE ERROR', e && e.stack || e); });
