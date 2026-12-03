import { G } from './state.js';

export const LANGS = [
  { id: 'en', label: 'English' },
  { id: 'fi', label: 'Suomi' },
];

export const lang = () => (G.s && G.s.settings.lang) || 'en';

export function t(key, vars) {
  let s = (lang() === 'fi' && FI[key]) || key;
  if (vars) s = s.replace(/\{(\w+)\}/g, (m, k) => (k in vars ? vars[k] : m));
  return s;
}

export const tn = (n, one, many, vars) => t(n === 1 ? one : many, { n, ...vars });

const FI = {
  'Your pet': 'Lemmikkisi',
  'Perfect day! Coins in the morning': 'Täydellinen päivä! Kolikot aamulla',
  '{n} need was low at bedtime': '{n} tarve jäi vajaaksi illalla',
  '{n} needs were low at bedtime': '{n} tarvetta jäi vajaaksi illalla',
  '{name} is full': '{name} on kylläinen',
  'Yum!': 'Nam!',
  'Sweet!': 'Herkkua!',
  'Squeaky clean!': 'Säihkyvän puhdas!',
  'Amen!': 'Aamen!',
  'Blessed!': 'Siunattu!',
  '{name} feels fine': '{name} voi hyvin',
  'All better!': 'Taas terve!',
  '{name} is up, but still sleepy': '{name} heräsi, mutta on vielä uninen',
  'Good night, {name}': 'Hyvää yötä, {name}',
  'Nap time': 'Päiväunien aika',
  '{name} is too tired to play': '{name} on liian väsynyt leikkimään',
  'A new basket has arrived…': 'Uusi kori on saapunut…',
  'Someone left a basket at your door…': 'Joku jätti korin ovellesi…',
  'A {baby} arrived!': '{Baby} saapui!',
  'Generation {n}': 'Sukupolvi {n}',
  '{name} grew up!': '{name} kasvoi!',
  'Now an adult {species}': 'Nyt aikuinen {species}',
  'Now a young {species}': 'Nyt nuori {species}',
  'Time to say goodbye': 'Hyvästien aika',
  'Goodbye': 'Hyvästi',
  '{name} has grown up happy and is ready to join the Family Tree.': '{name} on kasvanut onnelliseksi ja on valmis liittymään sukupuuhun.',
  '{name} missed you!': '{name} kaipasi sinua!',
  'Shh… {name} is sleeping': 'Hys… {name} nukkuu',

  Open: 'Avaa', Care: 'Hoida', Menu: 'Valikko', Pet: 'Silitä', 'Boo!': 'Pöö!',
  Choose: 'Valitse', OK: 'OK', Back: 'Takaisin', Browse: 'Selaa', 'Say goodbye': 'Hyvästele',
  Continue: 'Jatka', Adjust: 'Säädä', Done: 'Valmis', Change: 'Muuta', Set: 'Aseta', Next: 'Seuraava',
  Cancel: 'Peruuta', Letter: 'Kirjain', Pick: 'Valitse', Delete: 'Poista', Move: 'Liiku', Quit: 'Lopeta',

  Feed: 'Ruoki', 'Meal or snack': 'Ateria tai välipala',
  Play: 'Leiki', 'Mini-games': 'Minipelit',
  Clean: 'Pese', 'Bath and tidy up': 'Kylpy ja siivous',
  Medicine: 'Lääke', 'Feeling unwell': 'Ei voi hyvin', 'Not needed right now': 'Ei tarvetta nyt',
  Spirit: 'Henki', 'Pray or read the Bible': 'Rukoile tai lue Raamattua',
  Pray: 'Rukoile', 'A quiet prayer': 'Hiljainen rukous',
  Bible: 'Raamattu', 'Read a story': 'Lue kertomus',
  'Wake up': 'Herätä', Bedtime: 'Nukkumaan', Nap: 'Päiväunet',
  'Gently wake': 'Herätä hellästi', 'Tuck in for the night': 'Peittele yöksi', 'A short rest': 'Lyhyt lepo',
  Status: 'Tila', 'How is {name}?': 'Miten {name} voi?',
  Meal: 'Ateria', 'Fills the tummy': 'Täyttää masun',
  Snack: 'Välipala', 'A happy treat': 'Pieni herkku',
  Catch: 'Nappaa', 'Turn to move': 'Liiku kiekolla',
  Rhythm: 'Rytmi', 'Tap on the beat': 'Napauta tahdissa',

  MENU: 'VALIKKO', 'Family Tree': 'Sukupuu', Settings: 'Asetukset',
  'Day {n}': 'Päivä {n}', 'Day {n}/{total}': 'Päivä {n}/{total}',
  Bond: 'Side',

  Hunger: 'Kylläisyys', Happiness: 'Ilo', Energy: 'Energia', Cleanliness: 'Puhtaus', Health: 'Terveys',
  Baby: 'Vauva', Youngster: 'Nuori', Adult: 'Aikuinen',
  '1 week': '1 viikko', '3 weeks': '3 viikkoa', '2 months': '2 kuukautta', 'Until I say': 'Kunnes sanon',

  Dog: 'Koira', puppy: 'koiranpentu',
  Bunny: 'Pupu', 'baby bunny': 'pupunpoikanen',
  Lion: 'Leijona', 'lion cub': 'leijonanpentu',
  Squirrel: 'Orava', 'baby squirrel': 'oravanpoikanen',
  Capybara: 'Kapybara', 'capybara pup': 'kapybaranpoikanen',
  Llama: 'Laama', 'baby llama': 'laamanvarsa',
  Panda: 'Panda', 'panda cub': 'pandanpentu',
  Parrot: 'Papukaija', 'parrot chick': 'papukaijanpoikanen',

  SHOP: 'KAUPPA', WARDROBE: 'VAATEKAAPPI',
  Clothes: 'Vaatteet', Accessories: 'Asusteet', Room: 'Huone', Themes: 'Teemat',
  Outfit: 'Asu', Head: 'Pää', Face: 'Kasvot', Neck: 'Kaula', Wallpaper: 'Tapetti', Floor: 'Lattia',
  Rug: 'Matto', Plant: 'Kasvi', Wall: 'Seinä', Furniture: 'Huonekalu', Theme: 'Teema',
  'You need {n} more coins': 'Tarvitset vielä {n} kolikkoa',
  Buy: 'Osta', 'Buy this for {n} coins?': 'Ostetaanko tämä {n} kolikolla?',
  '{item} is yours!': '{item} on nyt sinun!',
  'Already in use': 'Jo käytössä',
  'Nothing here yet.': 'Täällä ei ole vielä mitään.',
  'Visit the Shop!': 'Käy kaupassa!',
  ON: 'PÄÄLLÄ', OFF: 'POIS', OWNED: 'OMA',
  'Buy for {n}': 'Osta: {n}', 'Take off': 'Riisu', 'In use': 'Käytössä', 'Use this': 'Käytä', 'Put on': 'Pue',
  NEW: 'UUTTA', arrivals: 'tuotteita',

  'Cozy Sweater': 'Villapaita', 'Sailor Top': 'Merimiespaita', Raincoat: 'Sadetakki',
  'Denim Overalls': 'Farkkuhaalari', 'Wool Scarf': 'Villahuivi', Bandana: 'Bandana', 'Bow Tie': 'Rusetti',
  'Bell Collar': 'Kellopanta', 'Straw Hat': 'Olkihattu', 'Pom Beanie': 'Tupsupipo', 'Party Hat': 'Juhlahattu',
  'Flower Clip': 'Kukkasolki', 'Ribbon Bow': 'Hiusrusetti', 'Tiny Crown': 'Pikkukruunu',
  'Round Glasses': 'Pyöreät lasit', Sunglasses: 'Aurinkolasit',
  'Peach Stripes': 'Persikkaraidat', 'Mint Dots': 'Minttupilkut', 'Cloud Sky': 'Pilvitaivas', 'Starry Night': 'Tähtiyö',
  'Oak Boards': 'Tammilankku', Tatami: 'Tatami', 'Checker Tiles': 'Ruutulaatat',
  'Cream Rug': 'Kermamatto', 'Flower Rug': 'Kukkamatto', 'Star Rug': 'Tähtimatto',
  'Potted Fern': 'Saniainen', Monstera: 'Peikonlehti', Cactus: 'Kaktus', Sunflower: 'Auringonkukka',
  'Wall Clock': 'Seinäkello', 'String Lights': 'Valosarja', 'Mountain Poster': 'Vuorijuliste',
  'Floor Lamp': 'Lattiavalaisin', Bookshelf: 'Kirjahylly', 'Toy Chest': 'Lelulaatikko',
  Mochi: 'Mochi', 'Mint Soda': 'Minttusooda', Sakura: 'Sakura', Midnight: 'Keskiyö', 'Candy Pop': 'Karkkipop',

  'Say goodbye to {name}?': 'Hyvästelläänkö {name}?',
  Yes: 'Kyllä', No: 'Ei', 'Not yet': 'Ei vielä',
  '{name} will join the Family Tree and a new animal will arrive.': '{name} liittyy sukupuuhun, ja uusi eläin saapuu.',
  NOW: 'NYT',
  '{species} · Generation {n}': '{species} · Sukupolvi {n}',
  'Day {n} · {stage}': 'Päivä {n} · {stage}',
  'Lived {n} day': 'Eli {n} päivän', 'Lived {n} days': 'Eli {n} päivää',
  '{n} perfect': '{n} täydellistä',
  'Your family tree starts here': 'Sukupuusi alkaa tästä',
  '{n} day together': '{n} päivä yhdessä',
  '{n} days together': '{n} päivää yhdessä',

  Volume: 'Äänenvoimakkuus', Brightness: 'Kirkkaus', Developer: 'Kehittäjä', 'Developer mode on': 'Kehittäjätila päällä',
  'FPS counter': 'FPS-laskuri', Troubleshooting: 'Vianmääritys', Scroll: 'Vieritä', Lifespan: 'Elinikä', Language: 'Kieli',
  'Pet name': 'Lemmikin nimi', 'Set clock': 'Aseta kello', 'Reset lineage': 'Nollaa suku',
  'Reset everything?': 'Nollataanko kaikki?', Erase: 'Poista', Keep: 'Säilytä',
  'This erases your pet, family tree, coins and items. It cannot be undone.': 'Tämä poistaa lemmikkisi, sukupuun, kolikot ja tavarat. Tätä ei voi perua.',
  'Clock set': 'Kello asetettu',

  'Name your {baby}': 'Nimeä uusi ystäväsi',
  'Change name': 'Vaihda nimi',
  'Welcome, {name}!': 'Tervetuloa, {name}!',
  'Hello, {name}!': 'Hei, {name}!',

  'Good morning!': 'Hyvää huomenta!',
  "Last night's bedtime check": 'Eilisillan tarkistus',
  'A perfect day!': 'Täydellinen päivä!',
  'From earlier perfect days': 'Aiemmista täydellisistä päivistä',
  'No coins this time': 'Ei kolikoita tällä kertaa',
  'Keep all six needs good until bedtime': 'Pidä kaikki kuusi tarvetta hyvinä iltaan asti',

  'Nice try!': 'Hyvä yritys!', 'Good!': 'Hyvä!', 'Great!': 'Mahtavaa!', 'Perfect!': 'Täydellistä!',
  'GO!': 'NYT!', 'Finish!': 'Loppu!', Caught: 'Napattu', Score: 'Pisteet', Good: 'Hyvä',
  'Happiness +{n}': 'Ilo +{n}', '{n} combo': '{n} putki',
};
