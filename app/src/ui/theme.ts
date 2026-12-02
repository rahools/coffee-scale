import { useColorScheme } from 'react-native';

const light = { bg: '#f7f3ee', card: '#ffffff', text: '#2b211b', sub: '#7a6c62', line: '#e4dbd2', accent: '#8a4b25', accentText: '#ffffff', good: '#2e7d4f', bad: '#b3261e', weight: '#8a4b25', flow: '#2a7f9e' };
const dark: typeof light = { bg: '#161210', card: '#221b17', text: '#f1e9e1', sub: '#a39488', line: '#3a2f28', accent: '#d9915c', accentText: '#1a120d', good: '#6cc48f', bad: '#f2867e', weight: '#d9915c', flow: '#6cb8d4' };

export type Theme = typeof light;
export const useTheme = (): Theme => (useColorScheme() === 'dark' ? dark : light);
