import {useCallback, useRef, useState} from 'react';

const SPEECH_DELAY_MS = 200;
const SPEECH_CLEAR_MS = 5000;

// Текст для экранного диктора. Фразы, пришедшие почти одновременно, он произносит одной строкой.
export function useSpeech() {
  const [text, setText] = useState('');
  const phrasesRef = useRef<string[]>([]);
  const timerRef = useRef(0);

  const say = useCallback((phrase: string) => {
    phrasesRef.current.push(phrase);
    setText('');
    clearTimeout(timerRef.current);
    // Пауза: диктор читает изменение, а не текст, появившийся вместе с самим блоком.
    timerRef.current = window.setTimeout(() => {
      setText(phrasesRef.current.join('. '));
      phrasesRef.current = [];
      timerRef.current = window.setTimeout(() => setText(''), SPEECH_CLEAR_MS);
    }, SPEECH_DELAY_MS);
  }, []);

  return [text, say] as const;
}
