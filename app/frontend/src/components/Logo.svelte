<script lang="ts">
  import icon from '../assets/icon.png'
  let { size = 22, animate = false }: { size?: number; animate?: boolean } = $props()
</script>

<img src={icon} width={size} height={size} alt="" aria-hidden="true" class:animate />

<style>
  img { display: block; flex: none; transition: width 0.15s, height 0.15s; }
  .animate { animation: breathe 2.4s ease-in-out infinite; }
  @keyframes breathe {
    0%, 100% { transform: scale(1); }
    50% { transform: scale(0.9); }
  }
</style>
