import react from '@vitejs/plugin-react';
import {defineConfig, type Plugin} from 'vite';
import {viteSingleFile} from 'vite-plugin-singlefile';

// npm run dev и npm run build:demo показывают пульт без платы: её ответы подменяет
// src/mocks/board.ts. В обычную сборку, которая уходит в прошивку, он не попадает.
const mockBoard: Plugin = {
  name: 'mock-board',
  apply: (_config, {command, mode}) => command === 'serve' || mode === 'demo',
  transformIndexHtml: {
    order: 'pre', // позже Vite уже не соберёт добавленный скрипт
    handler: () => [
      {
        tag: 'script',
        attrs: {type: 'module', src: '/src/mocks/board.ts'},
        injectTo: 'head-prepend', // раньше пульта: он сразу открывает WebSocket
      },
    ],
  },
};

export default defineConfig({
  // Плата отдаёт пульт одним ответом, поэтому скрипт и стили вставляются в index.html.
  plugins: [react(), viteSingleFile(), mockBoard],
  // Пульт открывают и на телевизорах, а у них старый Chrome.
  build: {target: ['chrome85', 'safari15.4', 'firefox98']},
});
