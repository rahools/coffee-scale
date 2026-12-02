import { Link } from 'expo-router';
import React from 'react';
import { ScrollView, StyleSheet, Text, View } from 'react-native';
import { BrewState, MODES, liveStable, stateAutoStart, stateUncalibrated } from '../protocol/codec';
import { useScale, useScaleContext } from '../state/ScaleProvider';
import { CurveChart } from '../ui/CurveChart';
import { fmtFlow, fmtRatio, fmtTime, fmtWeight } from '../ui/format';
import { Banner, Btn, Card, Segmented } from '../ui/parts';
import { useTheme } from '../ui/theme';

export default function Live() {
  const t = useTheme();
  const { client, recorder, demo, notice } = useScaleContext();
  const snap = useScale();
  const { live, state, status } = snap;
  const connected = status === 'connected';
  const run = live?.state === BrewState.Running;
  const oz = state ? (state.flags & 2) !== 0 : false;
  const cmd = (c: Parameters<typeof client.send>[0]) => client.send(c).catch((e) => console.warn('command failed', e));
  const curve = recorder.current?.curve ?? [];
  const summaryRatio = state && state.doseCg > 0 && live ? Math.round((live.weightCg * 100) / state.doseCg) : 0;

  return (
    <ScrollView contentContainerStyle={s.page}>
      {notice ? <Banner text={notice} /> : null}
      {!connected ? (
        <Banner text={status === 'idle' ? 'Not connected. Pick your scale in Settings.' : status === 'scanning' ? 'Looking for the scale…' : status === 'connecting' ? 'Connecting…' : 'Connection lost. Reconnecting…'} />
      ) : null}
      {snap.versionMismatch ? <Banner tone="bad" text="This scale uses a newer protocol than the app. Update the app." /> : null}
      {state && stateUncalibrated(state) ? <Banner text="The scale is not calibrated yet. Calibrate it from its menu (hold B)." /> : null}

      <Card style={{ alignItems: 'center', gap: 4 }}>
        <Text accessibilityLabel={live ? `${fmtWeight(live.weightCg, oz)} ${oz ? 'ounces' : 'grams'}` : 'no weight'} style={[s.weight, { color: t.text }]}>
          {live ? fmtWeight(live.weightCg, oz) : '––'}<Text style={[s.unit, { color: t.sub }]}> {oz ? 'oz' : 'g'}</Text>
        </Text>
        <Text style={{ color: t.sub, fontSize: 14 }}>
          {live && !liveStable(live) ? 'moving' : live ? 'stable' : ' '}{demo ? '  ·  demo scale' : ''}
        </Text>
        <View style={s.row3}>
          <Stat label="Time" value={live ? fmtTime(live.elapsedMs) : '–'} />
          <Stat label="Flow g/s" value={live ? fmtFlow(live.flowCgS) : '–'} />
          <Stat label={state && state.doseCg > 0 ? 'Ratio' : 'Battery'} value={state && state.doseCg > 0 ? fmtRatio(summaryRatio) : live ? `${live.batteryPct}%` : '–'} />
        </View>
      </Card>

      <Segmented options={[...MODES]} value={live?.mode ?? 1} disabled={!connected} onChange={(m) => cmd({ op: 'mode', mode: m })} />

      <View style={s.row}>
        <Btn label="Tare" disabled={!connected} onPress={() => cmd({ op: 'tare' })} style={{ flex: 1 }} />
        <Btn label={run ? 'Stop' : live?.state === BrewState.Stopped ? 'Resume' : 'Start'} kind="primary" disabled={!connected}
          onPress={() => cmd(run ? { op: 'stop' } : { op: 'start' })} style={{ flex: 2 }} />
        <Btn label="Reset" kind="danger" disabled={!connected} onPress={() => cmd({ op: 'reset' })} style={{ flex: 1 }} />
      </View>
      {state ? <Text style={{ color: t.sub }}>Auto-start is {stateAutoStart(state) ? 'on' : 'off'} (change it in Settings).</Text> : null}

      {curve.length > 1 ? <Card><CurveChart curve={curve} /></Card> : null}
      <Link href="/history" style={{ color: t.accent, fontSize: 16, paddingVertical: 8 }}>Brew history →</Link>
    </ScrollView>
  );
}

function Stat({ label, value }: { label: string; value: string }) {
  const t = useTheme();
  return (
    <View style={{ alignItems: 'center', flex: 1 }}>
      <Text style={{ color: t.text, fontSize: 24, fontWeight: '600', fontVariant: ['tabular-nums'] }}>{value}</Text>
      <Text style={{ color: t.sub, fontSize: 13 }}>{label}</Text>
    </View>
  );
}

const s = StyleSheet.create({
  page: { padding: 16, gap: 14 },
  weight: { fontSize: 72, fontWeight: '300', fontVariant: ['tabular-nums'] },
  unit: { fontSize: 28 },
  row: { flexDirection: 'row', gap: 10 },
  row3: { flexDirection: 'row', width: '100%', marginTop: 12 },
});
