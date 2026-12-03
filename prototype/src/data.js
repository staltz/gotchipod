export const W = 320, H = 240;

export const GOOD = 60;
export const PAYOUT = 100;
export const BED_HOUR = 21;
export const WAKE_HOUR = 7;
export const TUCK_HOUR = 19;

export const NEEDS = ['hunger', 'happy', 'energy', 'clean', 'health', 'spirit'];
export const NEED_INFO = {
  hunger: { label: 'Hunger', icon: 'bowl', color: '#FF9F43' },
  happy: { label: 'Happiness', icon: 'smile', color: '#FF6B9A' },
  energy: { label: 'Energy', icon: 'bolt', color: '#F7B801' },
  clean: { label: 'Cleanliness', icon: 'drop', color: '#3DB8F5' },
  health: { label: 'Health', icon: 'cross', color: '#4CC97B' },
  spirit: { label: 'Spirit', icon: 'faith', color: '#A55BE0' },
};

export const STAGES = ['baby', 'young', 'adult'];
export const STAGE_LABEL = ['Baby', 'Youngster', 'Adult'];

export const LIFESPANS = [
  { id: '1w', label: '1 week', days: 7 },
  { id: '3w', label: '3 weeks', days: 21 },
  { id: '2m', label: '2 months', days: 60 },
  { id: 'manual', label: 'Until I say', days: 21, manual: true },
];

export const SPECIES = {
  dog: {
    name: 'Dog', baby: 'puppy', coats: ['red', 'sesame', 'black'], bg: '#FFDCC4',
    names: ['Hachi', 'Kinako', 'Biscuit', 'Momo', 'Taro'],
  },
  bunny: {
    name: 'Bunny', baby: 'baby bunny', coats: ['snow', 'cocoa', 'ash'], bg: '#FFD9E3',
    names: ['Mochi', 'Clover', 'Dango', 'Pip', 'Cotton'],
  },
  lion: {
    name: 'Lion', baby: 'lion cub', coats: ['gold'], bg: '#FFF0B8',
    names: ['Leo', 'Sunny', 'Kiba', 'Saffron', 'Ember'],
  },
  squirrel: {
    name: 'Squirrel', baby: 'baby squirrel', coats: ['red', 'grey'], bg: '#F1E2CF',
    names: ['Acorn', 'Hazel', 'Nutmeg', 'Kuri', 'Pip'],
  },
  capybara: {
    name: 'Capybara', baby: 'capybara pup', coats: ['brown'], bg: '#D4F3EA',
    names: ['Yuzu', 'Mikan', 'Onsen', 'Kapi', 'Pudding'],
  },
  llama: {
    name: 'Llama', baby: 'baby llama', coats: ['cream', 'white', 'cocoa'], bg: '#E3DAFF',
    names: ['Paco', 'Quinoa', 'Alpi', 'Dolly', 'Fluff'],
  },
  panda: {
    name: 'Panda', baby: 'panda cub', coats: ['classic'], bg: '#DDF2CF',
    names: ['Bao', 'Lin Lin', 'Bamboo', 'Mei', 'Dumpling'],
  },
  parrot: {
    name: 'Parrot', baby: 'parrot chick', coats: ['scarlet', 'green', 'blue'], bg: '#CFE9FF',
    names: ['Kiwi', 'Mango', 'Pico', 'Tango', 'Rio'],
  },
};
export const SPECIES_RENAMED = { fox: 'dog', cat: 'squirrel', penguin: 'parrot', moonbear: 'panda', whitetiger: 'lion' };
export const SPECIES_IDS = Object.keys(SPECIES);

export const CATS = [
  { id: 'clothes', label: 'Clothes', icon: 'shirt' },
  { id: 'acc', label: 'Accessories', icon: 'hat' },
  { id: 'room', label: 'Room', icon: 'lamp' },
  { id: 'hud', label: 'Themes', icon: 'palette' },
];

export const SLOT_LABEL = {
  outfit: 'Outfit', hat: 'Head', face: 'Face', neck: 'Neck',
  wallpaper: 'Wallpaper', floor: 'Floor', rug: 'Rug', plant: 'Plant', wall: 'Wall', furn: 'Furniture',
  hud: 'Theme',
};

export const ITEMS = [
  { id: 'out_sweater', cat: 'clothes', slot: 'outfit', name: 'Cozy Sweater', price: 180, sw: '#E4572E', c: '#E4572E', c2: '#FFF1D6', pat: 'stripes' },
  { id: 'out_sailor', cat: 'clothes', slot: 'outfit', name: 'Sailor Top', price: 220, sw: '#2B4C7E', c: '#FFFFFF', c2: '#2B4C7E', pat: 'sailor' },
  { id: 'out_rain', cat: 'clothes', slot: 'outfit', name: 'Raincoat', price: 260, sw: '#FFD23F', c: '#FFD23F', c2: '#E59500', pat: 'buttons' },
  { id: 'out_denim', cat: 'clothes', slot: 'outfit', name: 'Denim Overalls', price: 240, sw: '#4F7CAC', c: '#4F7CAC', c2: '#F6C453', pat: 'overalls' },
  { id: 'neck_scarf', cat: 'clothes', slot: 'neck', name: 'Wool Scarf', price: 130, sw: '#D7263D', c: '#D7263D', c2: '#FFF1D6' },
  { id: 'neck_bandana', cat: 'clothes', slot: 'neck', name: 'Bandana', price: 90, sw: '#2EC4B6', c: '#2EC4B6', c2: '#FFFFFF' },
  { id: 'neck_bowtie', cat: 'clothes', slot: 'neck', name: 'Bow Tie', price: 110, sw: '#5F4BB6', c: '#5F4BB6', c2: '#F6C453' },
  { id: 'neck_bell', cat: 'clothes', slot: 'neck', name: 'Bell Collar', price: 100, sw: '#F6C453', c: '#D7263D', c2: '#F6C453' },
  { id: 'hat_straw', cat: 'acc', slot: 'hat', name: 'Straw Hat', price: 150, sw: '#F2D58A', c: '#F2D58A', c2: '#E4572E' },
  { id: 'hat_beanie', cat: 'acc', slot: 'hat', name: 'Pom Beanie', price: 120, sw: '#3A86FF', c: '#3A86FF', c2: '#FFFFFF' },
  { id: 'hat_party', cat: 'acc', slot: 'hat', name: 'Party Hat', price: 90, sw: '#FF70A6', c: '#FF70A6', c2: '#FFD670' },
  { id: 'hat_flower', cat: 'acc', slot: 'hat', name: 'Flower Clip', price: 80, sw: '#FF99C8', c: '#FF99C8', c2: '#FFE066' },
  { id: 'hat_bow', cat: 'acc', slot: 'hat', name: 'Ribbon Bow', price: 100, sw: '#EF476F', c: '#EF476F', c2: '#C9184A' },
  { id: 'hat_crown', cat: 'acc', slot: 'hat', name: 'Tiny Crown', price: 500, sw: '#FFC93C', c: '#FFC93C', c2: '#EF476F' },
  { id: 'face_round', cat: 'acc', slot: 'face', name: 'Round Glasses', price: 140, sw: '#C99700', c: '#C99700' },
  { id: 'face_sun', cat: 'acc', slot: 'face', name: 'Sunglasses', price: 200, sw: '#22223B', c: '#22223B' },
  { id: 'wp_peach', cat: 'room', slot: 'wallpaper', name: 'Peach Stripes', price: 0, sw: '#FFC9A8' },
  { id: 'wp_mint', cat: 'room', slot: 'wallpaper', name: 'Mint Dots', price: 200, sw: '#A8E6CF' },
  { id: 'wp_sky', cat: 'room', slot: 'wallpaper', name: 'Cloud Sky', price: 260, sw: '#9AD1F5' },
  { id: 'wp_night', cat: 'room', slot: 'wallpaper', name: 'Starry Night', price: 320, sw: '#3D3B8E' },
  { id: 'fl_oak', cat: 'room', slot: 'floor', name: 'Oak Boards', price: 0, sw: '#D9A066' },
  { id: 'fl_tatami', cat: 'room', slot: 'floor', name: 'Tatami', price: 220, sw: '#B9C27A' },
  { id: 'fl_check', cat: 'room', slot: 'floor', name: 'Checker Tiles', price: 240, sw: '#F4A6B8' },
  { id: 'rug_cream', cat: 'room', slot: 'rug', name: 'Cream Rug', price: 0, sw: '#FFF1D6' },
  { id: 'rug_flower', cat: 'room', slot: 'rug', name: 'Flower Rug', price: 160, sw: '#FF8FAB' },
  { id: 'rug_star', cat: 'room', slot: 'rug', name: 'Star Rug', price: 180, sw: '#4361EE' },
  { id: 'pl_fern', cat: 'room', slot: 'plant', name: 'Potted Fern', price: 0, sw: '#52B788' },
  { id: 'pl_monstera', cat: 'room', slot: 'plant', name: 'Monstera', price: 150, sw: '#2D6A4F' },
  { id: 'pl_cactus', cat: 'room', slot: 'plant', name: 'Cactus', price: 120, sw: '#74C69D' },
  { id: 'pl_sunflower', cat: 'room', slot: 'plant', name: 'Sunflower', price: 140, sw: '#FFC300' },
  { id: 'wall_clock', cat: 'room', slot: 'wall', name: 'Wall Clock', price: 130, sw: '#FFFFFF' },
  { id: 'wall_lights', cat: 'room', slot: 'wall', name: 'String Lights', price: 170, sw: '#FFD670' },
  { id: 'wall_poster', cat: 'room', slot: 'wall', name: 'Mountain Poster', price: 110, sw: '#70C1B3' },
  { id: 'furn_lamp', cat: 'room', slot: 'furn', name: 'Floor Lamp', price: 200, sw: '#FFB703' },
  { id: 'furn_shelf', cat: 'room', slot: 'furn', name: 'Bookshelf', price: 280, sw: '#A9744F' },
  { id: 'furn_toys', cat: 'room', slot: 'furn', name: 'Toy Chest', price: 190, sw: '#F94144' },
  { id: 'hud_mochi', cat: 'hud', slot: 'hud', name: 'Mochi', price: 0, sw: '#FF8A3D' },
  { id: 'hud_mint', cat: 'hud', slot: 'hud', name: 'Mint Soda', price: 150, sw: '#19B394' },
  { id: 'hud_sakura', cat: 'hud', slot: 'hud', name: 'Sakura', price: 150, sw: '#FF5C93' },
  { id: 'hud_night', cat: 'hud', slot: 'hud', name: 'Midnight', price: 200, sw: '#2A2D4A' },
  { id: 'hud_candy', cat: 'hud', slot: 'hud', name: 'Candy Pop', price: 200, sw: '#7B5CFF' },
];
export const ITEM = Object.fromEntries(ITEMS.map((i) => [i.id, i]));

export const OPTIONAL_SLOTS = ['outfit', 'hat', 'face', 'neck', 'wall', 'furn'];

export const DEFAULT_EQUIP = {
  outfit: null, hat: null, face: null, neck: null,
  wallpaper: 'wp_peach', floor: 'fl_oak', rug: 'rug_cream', plant: 'pl_fern', wall: null, furn: null,
  hud: 'hud_mochi',
};
export const DEFAULT_OWNED = ['wp_peach', 'fl_oak', 'rug_cream', 'pl_fern', 'hud_mochi'];

export const HUD_THEMES = {
  hud_mochi: {
    panel: '#FFF7E6', edge: '#E7CFA6', ink: '#5B3A1E', soft: '#7E654A',
    accent: '#FF8A3D', accentInk: '#FFFFFF', accent2: '#2FB5A0', track: '#EBDCC0',
    patA: '#FFE9C4', patB: '#FFDFAA', pat: 'dots', shade: 'rgba(91,58,30,.28)',
  },
  hud_mint: {
    panel: '#F2FFFA', edge: '#B4E4D3', ink: '#1F5548', soft: '#4A7A6E',
    accent: '#19B394', accentInk: '#FFFFFF', accent2: '#FF8FA3', track: '#D2EFE5',
    patA: '#CBF3E6', patB: '#B6EBDA', pat: 'stripes', shade: 'rgba(31,85,72,.28)',
  },
  hud_sakura: {
    panel: '#FFF5F8', edge: '#F5C2D3', ink: '#7A2E4C', soft: '#926274',
    accent: '#FF5C93', accentInk: '#FFFFFF', accent2: '#69B58C', track: '#FBDCE6',
    patA: '#FFDCE7', patB: '#FFCADB', pat: 'petals', shade: 'rgba(122,46,76,.26)',
  },
  hud_night: {
    panel: '#2B2E4E', edge: '#51558A', ink: '#F5F2FF', soft: '#A9A8D6',
    accent: '#FFC857', accentInk: '#3A2A00', accent2: '#7FD8FF', track: '#3E426C',
    patA: '#23264A', patB: '#2C3058', pat: 'stars', shade: 'rgba(8,8,26,.45)',
  },
  hud_candy: {
    panel: '#FFFFFF', edge: '#D5CCFF', ink: '#3D2C8D', soft: '#686095',
    accent: '#7B5CFF', accentInk: '#FFFFFF', accent2: '#FF7AC6', track: '#E7E2FF',
    patA: '#E6DFFF', patB: '#D8CEFF', pat: 'checks', shade: 'rgba(61,44,141,.26)',
  },
};
