import React from 'react';
import { Pressable, StyleSheet, Text, View, ViewStyle } from 'react-native';
import { useTheme } from './theme';

export function Btn({ label, onPress, kind = 'plain', disabled, style }: { label: string; onPress(): void; kind?: 'plain' | 'primary' | 'danger'; disabled?: boolean; style?: ViewStyle }) {
  const t = useTheme();
  const bg = kind === 'primary' ? t.accent : t.card;
  const fg = kind === 'primary' ? t.accentText : kind === 'danger' ? t.bad : t.text;
  return (
    <Pressable accessibilityRole="button" accessibilityState={{ disabled }} disabled={disabled} onPress={onPress}
      style={({ pressed }) => [s.btn, { backgroundColor: bg, borderColor: t.line, opacity: disabled ? 0.4 : pressed ? 0.7 : 1 }, style]}>
      <Text style={{ color: fg, fontSize: 16, fontWeight: '600' }}>{label}</Text>
    </Pressable>
  );
}

export function Segmented({ options, value, onChange, disabled }: { options: string[]; value: number; onChange(i: number): void; disabled?: boolean }) {
  const t = useTheme();
  return (
    <View style={[s.seg, { borderColor: t.line, backgroundColor: t.card, opacity: disabled ? 0.4 : 1 }]}>
      {options.map((o, i) => (
        <Pressable key={o} accessibilityRole="button" accessibilityState={{ selected: i === value }} disabled={disabled} onPress={() => onChange(i)}
          style={[s.segItem, i === value && { backgroundColor: t.accent }]}>
          <Text style={{ color: i === value ? t.accentText : t.text, fontWeight: '600' }}>{o}</Text>
        </Pressable>
      ))}
    </View>
  );
}

export function Card({ children, style }: { children: React.ReactNode; style?: ViewStyle }) {
  const t = useTheme();
  return <View style={[s.card, { backgroundColor: t.card, borderColor: t.line }, style]}>{children}</View>;
}

export function Banner({ text, tone = 'warn' }: { text: string; tone?: 'warn' | 'bad' }) {
  const t = useTheme();
  return <View style={[s.banner, { borderColor: tone === 'bad' ? t.bad : t.accent }]}><Text style={{ color: t.text }}>{text}</Text></View>;
}

const s = StyleSheet.create({
  btn: { minHeight: 48, paddingHorizontal: 18, borderRadius: 12, borderWidth: 1, alignItems: 'center', justifyContent: 'center' },
  seg: { flexDirection: 'row', borderWidth: 1, borderRadius: 12, overflow: 'hidden' },
  segItem: { flex: 1, minHeight: 44, alignItems: 'center', justifyContent: 'center' },
  card: { borderWidth: 1, borderRadius: 16, padding: 16 },
  banner: { borderWidth: 1, borderRadius: 12, padding: 12 },
});
