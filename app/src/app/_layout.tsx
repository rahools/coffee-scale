import { Tabs } from 'expo-router';
import { StatusBar } from 'expo-status-bar';
import React from 'react';
import { ScaleProvider } from '../state/ScaleProvider';
import { useTheme } from '../ui/theme';

function Inner() {
  const t = useTheme();
  return (
    <>
      <StatusBar style="auto" />
      <Tabs screenOptions={{
        headerStyle: { backgroundColor: t.bg }, headerTintColor: t.text, headerShadowVisible: false,
        tabBarStyle: { backgroundColor: t.card, borderTopColor: t.line }, tabBarActiveTintColor: t.accent, tabBarInactiveTintColor: t.sub,
        tabBarLabelStyle: { fontSize: 14, fontWeight: '600' }, tabBarIconStyle: { display: 'none' },
        sceneStyle: { backgroundColor: t.bg },
      }}>
        <Tabs.Screen name="index" options={{ title: 'Scale', tabBarLabel: 'Scale' }} />
        <Tabs.Screen name="history" options={{ title: 'History', tabBarLabel: 'History' }} />
        <Tabs.Screen name="settings" options={{ title: 'Settings', tabBarLabel: 'Settings' }} />
        <Tabs.Screen name="brew/[id]" options={{ href: null, title: 'Brew' }} />
      </Tabs>
    </>
  );
}

export default function Layout() {
  return <ScaleProvider><Inner /></ScaleProvider>;
}
