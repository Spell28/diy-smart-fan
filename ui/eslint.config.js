import js from '@eslint/js';
import reactHooks from 'eslint-plugin-react-hooks';
import {defineConfig, globalIgnores} from 'eslint/config';
import tseslint from 'typescript-eslint';

export default defineConfig([
  globalIgnores(['dist', 'dist-demo']),
  js.configs.recommended,
  tseslint.configs.recommended,
  reactHooks.configs.flat.recommended,
  {
    rules: {
      eqeqeq: 'error',
      'id-length': ['error', {min: 2, exceptions: ['x', 'y']}],
      'no-nested-ternary': 'error',
      'one-var': ['error', 'never'],
    },
  },
]);
