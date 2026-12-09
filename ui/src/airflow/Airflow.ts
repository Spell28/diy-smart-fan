// Фон: линии летят из центра экрана на зрителя. Густота зависит от ступени, скорость
// и длина следа — ещё и от ватт. На каждый удар пульса поток ускоряется и светлеет,
// у порога пульса краснеет. Не больше 30 кадров в секунду; при скрытой вкладке или
// стоящем вентиляторе не рисуется. При «меньше движения» — неподвижный кадр.

const MINT = [111, 227, 214];
const HEART_RED = [255, 111, 125];

// Глубина: 1 — далеко, у нуля — перед глазами.
const FAR = 1;
const NEAR = 0.06;

const MAX_STAGE = 8;
const MAX_PARTICLES = 700;
const FIRST_FRAME_PARTICLES = 60;
const HAZE_SHARE = 0.18;
const OFFSCREEN_MARGIN = 80;
const MIN_VISIBLE_ALPHA = 0.004;

const MAX_CANVAS_WIDTH = 1600; // на 4K рисуем в меньшем разрешении
const MAX_PIXEL_RATIO = 2;

const MIN_FRAME_SECONDS = 1 / 32;
const MAX_FRAME_SECONDS = 0.1;

const MIN_HEART_RATE = 30;
const MIN_FTP = 50;
const MAX_EFFORT = 1.6;
const HEAT_RANGE_BPM = 25; // за сколько ударов до порога поток начинает краснеть

interface Point {
  x: number;
  y: number;
}

interface Particle extends Point {
  depth: number;
  speed: number;
  width: number;
  opacity: number;
}

export interface Ride {
  watts: number;
  heartRate: number;
}

export interface Limits {
  ftp: number;
  maxHeartRate: number; // 0 — за пульсом не следим
}

const clamp = (value: number, min: number, max: number) => Math.min(max, Math.max(min, value));

const randomBetween = (min: number, max: number) => min + Math.random() * (max - min);

const randomDepth = () => randomBetween(NEAR, FAR);

// x, y — смещение от оси взгляда, на экране это центр + (x, y) / depth.
// Центр пустой: там линии почти не двигались бы. Часть линий — широкая бледная дымка.
function createParticle(depth: number): Particle {
  const angle = Math.random() * Math.PI * 2;
  const radius = 0.12 + Math.random() ** 0.7 * 0.9;
  const isHaze = Math.random() < HAZE_SHARE;
  return {
    x: Math.cos(angle) * radius,
    y: Math.sin(angle) * radius,
    depth: depth * randomBetween(0.85, 1),
    speed: isHaze ? randomBetween(0.7, 0.9) : randomBetween(0.85, 1.15),
    width: isHaze ? randomBetween(3, 6) : randomBetween(0.7, 1.6),
    opacity: isHaze ? 0.07 : 1,
  };
}

export class Airflow {
  #canvas: HTMLCanvasElement;
  #context: CanvasRenderingContext2D;
  #isStill = false;

  // Размер холста в его точках; pixelScale — сколько их в одной точке страницы.
  #width = 0;
  #height = 0;
  #pixelScale = 1;
  #focalLength = 1;

  // Данные приходят раз в секунду...
  #stage = 0;
  #ride: Ride = {watts: 0, heartRate: 0};
  #limits: Limits = {ftp: 200, maxHeartRate: 0};

  // ...а для рисования сглаживаются.
  #power = 0; // обороты вентилятора, 0…1
  #effort = 0; // ватты к FTP, 1 — на пороге
  #heat = 0; // близость к порогу пульса, 0…1
  #heartPhase = 0; // 0…1 от удара до удара

  #particles: Particle[] = [];
  #spawnDebt = 0;
  #frameRequest = 0;
  #lastFrameAt = 0;

  constructor(canvas: HTMLCanvasElement) {
    this.#canvas = canvas;
    this.#context = canvas.getContext('2d')!;
    this.#measure();
    addEventListener('resize', this.#handleResize);
    document.addEventListener('visibilitychange', this.#handleVisibility);
  }

  destroy() {
    removeEventListener('resize', this.#handleResize);
    document.removeEventListener('visibilitychange', this.#handleVisibility);
    cancelAnimationFrame(this.#frameRequest);
  }

  setStage(stage: number) {
    if (stage === this.#stage) return;
    this.#stage = stage;
    this.#wake();
  }

  setRide(ride: Ride) {
    this.#ride = ride;
  }

  setLimits(limits: Limits) {
    this.#limits = limits;
  }

  // true — вместо движения неподвижный кадр.
  setStill(isStill: boolean) {
    if (isStill === this.#isStill) return;
    this.#isStill = isStill;
    this.#particles = [];
    this.#power = 0;
    this.#wake();
  }

  #handleResize = () => {
    this.#measure();
    this.#wake();
  };

  #handleVisibility = () => {
    this.#lastFrameAt = 0;
    this.#wake();
  };

  #measure() {
    const pixelRatio = Math.min(devicePixelRatio || 1, MAX_PIXEL_RATIO);
    this.#pixelScale = Math.min(pixelRatio, MAX_CANVAS_WIDTH / innerWidth);
    this.#width = Math.round(innerWidth * this.#pixelScale);
    this.#height = Math.round(innerHeight * this.#pixelScale);
    this.#focalLength = Math.hypot(this.#width, this.#height) * 0.32; // поток доходит до углов
    // Запись размера стирает холст, даже если размер тот же.
    if (this.#canvas.width !== this.#width || this.#canvas.height !== this.#height) {
      this.#canvas.width = this.#width;
      this.#canvas.height = this.#height;
    }
  }

  // ---------- кадры ----------

  #isActive() {
    return this.#stage > 0 || this.#power > 0 || this.#particles.length > 0;
  }

  #wake() {
    if (this.#isStill) this.#drawStillFrame();
    else if (!this.#frameRequest && !document.hidden && this.#isActive()) this.#requestFrame();
  }

  #requestFrame() {
    this.#frameRequest = requestAnimationFrame(timestamp => this.#renderFrame(timestamp));
  }

  #renderFrame(timestamp: number) {
    this.#frameRequest = 0;
    if (document.hidden || this.#isStill) return; // неподвижный кадр уже нарисовал #wake()

    const isFirstFrame = this.#lastFrameAt === 0;
    const elapsed = isFirstFrame ? 0 : (timestamp - this.#lastFrameAt) / 1000;
    if (!isFirstFrame && elapsed < MIN_FRAME_SECONDS) {
      this.#requestFrame();
      return;
    }
    this.#lastFrameAt = timestamp;

    const seconds = Math.min(MAX_FRAME_SECONDS, elapsed);
    this.#followRide(seconds);
    this.#spawnParticles(seconds);
    this.#moveParticles(seconds);
    this.#draw();

    if (this.#isActive()) this.#requestFrame();
    else this.#lastFrameAt = 0;
  }

  #drawStillFrame() {
    this.#particles = [];
    this.#power = this.#stage / MAX_STAGE;
    this.#heartPhase = 0.5;
    const particleCount = this.#stage ? 40 + this.#stage * 14 : 0;
    this.#addParticles(particleCount);
    this.#moveParticles(0);
    this.#draw();
    this.#particles = [];
    this.#power = 0;
  }

  // ---------- тренировка ----------

  #followRide(seconds: number) {
    this.#followStage(seconds);
    this.#followEffort(seconds);
    this.#followHeart(seconds);
  }

  // Мотор: разгон ~1 с, выбег — ровный, с полной до нуля ~2 с.
  #followStage(seconds: number) {
    const target = this.#stage / MAX_STAGE;
    if (target > this.#power) this.#power += (target - this.#power) * Math.min(1, seconds * 1.6);
    else this.#power = Math.max(target, this.#power - seconds * 0.45);
  }

  // Сглажено за ~0,7 с.
  #followEffort(seconds: number) {
    const target = Math.min(MAX_EFFORT, this.#ride.watts / Math.max(MIN_FTP, this.#limits.ftp));
    this.#effort += (target - this.#effort) * Math.min(1, seconds * 1.4);
  }

  // Краснеет медленно, за ~3 с; полностью — на пороге пульса.
  #followHeart(seconds: number) {
    const {heartRate} = this.#ride;
    const {maxHeartRate} = this.#limits;
    const isHeatKnown = heartRate > 0 && maxHeartRate > 0;
    const target = isHeatKnown
      ? clamp((heartRate - maxHeartRate + HEAT_RANGE_BPM) / HEAT_RANGE_BPM, 0, 1)
      : 0;
    this.#heat += (target - this.#heat) * Math.min(1, seconds * 0.35);
    if (heartRate >= MIN_HEART_RATE) {
      this.#heartPhase = (this.#heartPhase + (seconds * heartRate) / 60) % 1;
    }
  }

  // Сила толчка: удар и второй, слабее, через 0,2 с.
  #heartThump() {
    const {heartRate} = this.#ride;
    if (heartRate < MIN_HEART_RATE) return 0;
    const sinceBeat = (this.#heartPhase * 60) / heartRate;
    const secondBeat = sinceBeat > 0.2 ? 0.55 * Math.exp(-(sinceBeat - 0.2) * 11) : 0;
    return Math.exp(-sinceBeat * 9) + secondBeat;
  }

  // ---------- линии ----------

  #addParticles(count: number) {
    for (let added = 0; added < count; added++) {
      this.#particles.push(createParticle(randomDepth()));
    }
  }

  #spawnParticles(seconds: number) {
    if (this.#power > 0) {
      // Первый кадр после остановки: заполняем всю глубину, иначе поток начнётся из точки.
      if (!this.#particles.length) this.#addParticles(FIRST_FRAME_PARTICLES);
      // Большой экран — больше потоков, чтобы густота была как на телефоне.
      const diagonal = Math.hypot(this.#width, this.#height) / this.#pixelScale;
      const density = clamp(diagonal / 1000, 1, 2.2);
      this.#spawnDebt += seconds * (30 + this.#power * 230) * density;
    }
    while (this.#spawnDebt >= 1 && this.#particles.length < MAX_PARTICLES) {
      this.#particles.push(createParticle(FAR));
      this.#spawnDebt--;
    }
  }

  #project({x, y}: Point, depth: number): Point {
    return {
      x: this.#width / 2 + (x / depth) * this.#focalLength,
      y: this.#height / 2 + (y / depth) * this.#focalLength,
    };
  }

  #isOnScreen({x, y}: Point) {
    return (
      x >= -OFFSCREEN_MARGIN &&
      y >= -OFFSCREEN_MARGIN &&
      x <= this.#width + OFFSCREEN_MARGIN &&
      y <= this.#height + OFFSCREEN_MARGIN
    );
  }

  // Скорость — немного от вентилятора, остальное от усилия; удар сердца подталкивает.
  #moveParticles(seconds: number) {
    const thump = this.#heartThump();
    const speed = (0.2 + this.#power * 0.55 + this.#effort * 0.8) * (1 + thump * 0.45);
    this.#particles = this.#particles.filter(particle => {
      particle.depth -= speed * particle.speed * seconds;
      if (particle.depth <= NEAR) return false;
      if (!this.#isOnScreen(this.#project(particle, particle.depth))) return false;
      // Вентилятор встал: невидимые линии не досчитываем.
      return this.#power > 0 || this.#alphaOf(particle, thump) >= MIN_VISIBLE_ALPHA;
    });
  }

  // Линия проявляется, приближаясь, и светлеет с оборотами и ударом сердца.
  #alphaOf({depth, opacity}: Particle, thump: number) {
    const nearness = 1 - depth;
    const brightness = (0.04 + 0.34 * this.#power) * Math.min(1, this.#power * 6);
    const fadeIn = Math.min(1, nearness * 3) * (0.35 + 0.65 * nearness);
    return opacity * brightness * fadeIn * (1 + thump * 0.8);
  }

  #colorChannels() {
    return MINT.map((mint, index) =>
      Math.round(mint + (HEART_RED[index] - mint) * this.#heat),
    ).join(',');
  }

  #draw() {
    const context = this.#context;
    const thump = this.#heartThump();
    const color = this.#colorChannels();
    const trailLength = 0.05 + this.#power * 0.08 + this.#effort * 0.17; // тоже в глубине

    context.clearRect(0, 0, this.#width, this.#height);
    context.lineCap = 'round';
    for (const particle of this.#particles) {
      const {depth, speed, width} = particle;
      const head = this.#project(particle, depth);
      const tail = this.#project(particle, Math.min(FAR, depth + trailLength * speed));
      const alpha = Math.min(1, this.#alphaOf(particle, thump));
      context.strokeStyle = `rgba(${color},${alpha.toFixed(3)})`;
      context.lineWidth = width * this.#pixelScale * (0.35 + (1 - depth) * 1.4);
      context.beginPath();
      context.moveTo(tail.x, tail.y);
      context.lineTo(head.x, head.y);
      context.stroke();
    }
  }
}
