import { Link } from 'expo-router';
import React from 'react';
import { FlatList, Pressable, StyleSheet, Text, View } from 'react-native';
import { historyToCsv, MODE_NAMES } from '../brew/csv';
import { shareCsv } from '../share';
import { useScaleContext } from '../state/ScaleProvider';
import { fmtDate, fmtRatio, fmtTime, fmtWeight } from '../ui/format';
import { Btn, Card } from '../ui/parts';
import { useTheme } from '../ui/theme';

export default function History() {
  const t = useTheme();
  const { records } = useScaleContext();
  return (
    <FlatList
      data={records}
      keyExtractor={(r) => r.id}
      contentContainerStyle={s.page}
      ListHeaderComponent={records.length ? <Btn label="Export all as CSV" onPress={() => shareCsv('coffee-scale-history.csv', historyToCsv(records))} /> : undefined}
      ListEmptyComponent={<Text style={{ color: t.sub, textAlign: 'center', marginTop: 40 }}>No brews yet. Start the timer on the Scale tab and a brew is saved when you stop it.</Text>}
      renderItem={({ item: r }) => (
        <Link href={{ pathname: '/brew/[id]', params: { id: r.id } }} asChild>
          <Pressable accessibilityRole="button">
            <Card style={{ gap: 4 }}>
              <View style={s.rowBetween}>
                <Text style={{ color: t.text, fontSize: 18, fontWeight: '600' }}>
                  {r.summary ? `${fmtWeight(r.summary.yieldCg)} g` : '–'}{r.summary && r.summary.doseCg > 0 ? `  ·  ${fmtRatio(r.summary.ratioX100)}` : ''}
                </Text>
                <Text style={{ color: t.sub, fontVariant: ['tabular-nums'] }}>{r.summary ? fmtTime(r.summary.durationMs) : ''}</Text>
              </View>
              <Text style={{ color: t.sub }}>{fmtDate(r.startedAt)}  ·  {MODE_NAMES[r.mode] ?? ''}{r.notes.bean ? `  ·  ${r.notes.bean}` : ''}{r.partial ? '  ·  partial' : ''}</Text>
            </Card>
          </Pressable>
        </Link>
      )}
      ItemSeparatorComponent={() => <View style={{ height: 10 }} />}
    />
  );
}

const s = StyleSheet.create({ page: { padding: 16, gap: 10 }, rowBetween: { flexDirection: 'row', justifyContent: 'space-between' } });
