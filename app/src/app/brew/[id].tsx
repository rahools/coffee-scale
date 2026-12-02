import { router, useLocalSearchParams } from 'expo-router';
import React, { useEffect, useRef, useState } from 'react';
import { Alert, ScrollView, StyleSheet, Text, TextInput, View } from 'react-native';
import { brewToCsv, MODE_NAMES } from '../../brew/csv';
import { BrewRecord, Notes } from '../../brew/recorder';
import { shareCsv } from '../../share';
import { useScaleContext } from '../../state/ScaleProvider';
import { CurveChart } from '../../ui/CurveChart';
import { fmtDate, fmtFlow, fmtRatio, fmtTime, fmtWeight } from '../../ui/format';
import { Btn, Card, Segmented } from '../../ui/parts';
import { useTheme } from '../../ui/theme';

export default function Brew() {
  const t = useTheme();
  const { id } = useLocalSearchParams<{ id: string }>();
  const { records, saveRecord, removeRecord } = useScaleContext();
  const rec = records.find((r) => r.id === id);
  const [notes, setNotes] = useState<Notes>({});
  const loaded = useRef<string | undefined>(undefined);
  useEffect(() => { if (rec && loaded.current !== rec.id) { loaded.current = rec.id; setNotes(rec.notes); } }, [rec]);

  if (!rec) return <View style={s.page}><Text style={{ color: t.sub }}>This brew is gone.</Text><Btn label="Back" onPress={() => router.back()} /></View>;
  const sum = rec.summary;
  const edit = (p: Partial<Notes>) => setNotes((n) => ({ ...n, ...p }));
  const save = () => saveRecord({ ...rec, notes });
  const input = [s.input, { color: t.text, borderColor: t.line, backgroundColor: t.card }];

  return (
    <ScrollView contentContainerStyle={s.page} keyboardShouldPersistTaps="handled">
      <Text style={{ color: t.sub }}>{fmtDate(rec.startedAt)}  ·  {MODE_NAMES[rec.mode]}{rec.partial ? '  ·  partial (app joined late)' : ''}</Text>
      <Card><CurveChart curve={rec.curve} /></Card>
      {sum ? (
        <Card style={{ gap: 6 }}>
          <Row k="Yield" v={`${fmtWeight(sum.yieldCg)} g`} />
          {sum.doseCg > 0 ? <Row k="Dose" v={`${fmtWeight(sum.doseCg)} g`} /> : null}
          {sum.doseCg > 0 ? <Row k="Ratio" v={fmtRatio(sum.ratioX100)} /> : null}
          <Row k="Time" v={fmtTime(sum.durationMs)} />
          <Row k="Average flow" v={`${fmtFlow(sum.avgFlowCgS)} g/s`} />
          <Row k="Peak flow" v={`${fmtFlow(sum.peakFlowCgS)} g/s`} />
        </Card>
      ) : null}
      <Card style={{ gap: 10 }}>
        <TextInput style={input} placeholder="Beans" placeholderTextColor={t.sub} value={notes.bean ?? ''} onChangeText={(v) => edit({ bean: v })} onEndEditing={save} />
        <TextInput style={input} placeholder="Grind setting" placeholderTextColor={t.sub} value={notes.grind ?? ''} onChangeText={(v) => edit({ grind: v })} onEndEditing={save} />
        <TextInput style={[...input, { minHeight: 80, textAlignVertical: 'top' }]} placeholder="Notes" placeholderTextColor={t.sub} multiline value={notes.note ?? ''} onChangeText={(v) => edit({ note: v })} onEndEditing={save} />
        <Text style={{ color: t.sub }}>Rating</Text>
        <Segmented options={['–', '1', '2', '3', '4', '5']} value={notes.rating ?? 0} onChange={(i) => { edit({ rating: i || undefined }); void saveRecord({ ...rec, notes: { ...notes, rating: i || undefined } }); }} />
      </Card>
      <Btn label="Export this brew as CSV" onPress={() => shareCsv(`brew-${rec.id.slice(0, 16).replace(/[:T]/g, '-')}.csv`, brewToCsv({ ...rec, notes } as BrewRecord))} />
      <Btn label="Delete brew" kind="danger" onPress={() => Alert.alert('Delete this brew?', 'This cannot be undone.', [
        { text: 'Cancel', style: 'cancel' },
        { text: 'Delete', style: 'destructive', onPress: async () => { await removeRecord(rec.id); router.back(); } },
      ])} />
    </ScrollView>
  );
}

function Row({ k, v }: { k: string; v: string }) {
  const t = useTheme();
  return <View style={s.row}><Text style={{ color: t.sub }}>{k}</Text><Text style={{ color: t.text, fontWeight: '600', fontVariant: ['tabular-nums'] }}>{v}</Text></View>;
}

const s = StyleSheet.create({
  page: { padding: 16, gap: 14 },
  row: { flexDirection: 'row', justifyContent: 'space-between' },
  input: { borderWidth: 1, borderRadius: 10, padding: 12, fontSize: 16 },
});
