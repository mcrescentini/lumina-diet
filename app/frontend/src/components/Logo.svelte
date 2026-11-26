<script lang="ts">
  let { size = 22, animate = false }: { size?: number; animate?: boolean } = $props()
  const id = Math.random().toString(36).slice(2)
</script>

<svg width={size} height={size * 1.4} viewBox="300 220 424 600" aria-hidden="true" class:animate>
  <defs>
    <linearGradient id="g{id}" x1="0.2" y1="0" x2="0.8" y2="1">
      <stop offset="0" stop-color="#ffd27a" /><stop offset="0.55" stop-color="#ffa53a" /><stop offset="1" stop-color="#f2711c" />
    </linearGradient>
    <clipPath id="c{id}">
      <path d="M512 228 C566 330 712 452 712 612 A200 200 0 0 1 312 612 C312 452 458 330 512 228 Z" />
    </clipPath>
  </defs>
  <path d="M512 228 C566 330 712 452 712 612 A200 200 0 0 1 312 612 C312 452 458 330 512 228 Z" fill="url(#g{id})" />
  <g clip-path="url(#c{id})">
    <path d="M312 520 L512 228 L560 228 L380 812 L312 812 Z" fill="#fff6e0" fill-opacity="0.45" />
    <g class="bands">
      <rect x="300" y="664" width="430" height="22" fill="#16181c" fill-opacity="0.2" />
      <rect x="300" y="712" width="430" height="12" fill="#16181c" fill-opacity="0.16" />
      <rect x="300" y="748" width="430" height="6" fill="#16181c" fill-opacity="0.12" />
    </g>
  </g>
</svg>

<style>
  svg { display: block; flex: none; }
  .animate .bands { animation: thin 2.4s ease-in-out infinite; transform-box: fill-box; }
  @keyframes thin {
    0%, 100% { transform: translateY(0) scaleY(1); opacity: 1; }
    50% { transform: translateY(-140px) scaleY(0.5); opacity: 0.6; }
  }
</style>
