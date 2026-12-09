import {Component, type ReactNode} from 'react';

// Ошибка в коде страницы: вместо пустого экрана — объяснение и кнопка.
export class ErrorBoundary extends Component<{children: ReactNode}, {hasError: boolean}> {
  state = {hasError: false};

  static getDerivedStateFromError() {
    return {hasError: true};
  }

  render() {
    if (!this.state.hasError) return this.props.children;
    return (
      <main className="remote" role="alert">
        <h1>Пульт сломался</h1>
        <p>Вентилятор работает как работал. Обновите страницу, чтобы снова им управлять.</p>
        <button className="button" onClick={() => location.reload()}>
          Обновить страницу
        </button>
      </main>
    );
  }
}
