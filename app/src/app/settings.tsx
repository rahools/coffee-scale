import React, { useEffect } from 'react';
import { ScrollView, StyleSheet, Switch, Text, View } from 'react-native';
import { VERSION, stateAutoStart } from '../protocol/codec';
import { useScale, useScaleContext } from '../state/ScaleProvider';
import { Banner, Btn, Card } from '../ui/parts';
import { useTheme } from '../ui/theme';

export default function Settings() {
  const t = useTheme();
  const { client, demo, setDemo, notice } = useScaleContext();
  const snap = useScale();
  const connected = snap.status === 'connected';
  useEffect(() => () => client.stopScanning(), [client]);

  return (
    <ScrollView contentContainerStyle={s.page}>
      {notice ? <Banner text={notice} /> : null}
      <Card style={{ gap: 10 }}>
        <Text style={[s.h, { color: t.text }]}>Scale</Text>
        <Text style={{ color: t.sub }}>
          {connected ? `Connected to ${snap.device?.name ?? 'scale'}` : snap.status === 'idle' ? 'Not connected' : snap.status === 'scanning' ? 'Scanning…' : snap.status === 'connecting' ? 'Connecting…' : 'Reconnecting…'}
          {snap.error ? `\n${snap.error}` : ''}
        </Text>
        {connected ? <Btn label="Disconnect" onPress={() => void client.disconnect()} /> : (
          <>
            <Btn label={snap.status === 'scanning' ? 'Stop scanning' : 'Scan for scales'} onPress={() => (snap.status === 'scanning' ? client.stopScanning() : client.startScan())} />
            {snap.devices.map((d) => (
              <Btn key={d.id} kind="primary" label={`${d.name}${d.rssi != null ? `  (${d.rssi} dBm)` : ''}`} onPress={() => void client.connect(d)} />
            ))}
            {snap.status === 'scanning' && snap.devices.length === 0 ? <Text style={{ color: t.sub }}>Press button A on the scale to wake it.</Text> : null}
          </>
        )}
        <Text style={{ color: t.sub, fontSize: 13 }}>The first command asks you to pair: accept the Android prompt.</Text>
      </Card>

      {connected && snap.state ? (
        <Card style={{ gap: 10 }}>
          <Text style={[s.h, { color: t.text }]}>On the scale</Text>
          <View style={s.row}>
            <Text style={{ color: t.text, fontSize: 16 }}>Auto-start the timer</Text>
            <Switch value={stateAutoStart(snap.state)} onValueChange={(on) => void client.send({ op: 'autoStart', on })} />
          </View>
          <Text style={{ color: t.sub }}>Battery {snap.state.batteryPct}% ({snap.state.batteryMv} mV)  ·  protocol v{snap.state.version} (app v{VERSION})</Text>
        </Card>
      ) : null}

      <Card style={{ gap: 10 }}>
        <View style={s.row}>
          <Text style={{ color: t.text, fontSize: 16, flex: 1 }}>Demo scale (no hardware)</Text>
          <Switch value={demo} onValueChange={setDemo} />
        </View>
        <Text style={{ color: t.sub }}>A simulated scale that pours a brew, for trying the app. Brews it records are saved in your history like real ones.</Text>
      </Card>
    </ScrollView>
  );
}

const s = StyleSheet.create({ page: { padding: 16, gap: 14 }, h: { fontSize: 20, fontWeight: '600' }, row: { flexDirection: 'row', alignItems: 'center', justifyContent: 'space-between', gap: 12 } });
