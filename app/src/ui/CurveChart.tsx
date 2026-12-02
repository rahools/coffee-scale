import React from 'react';
import { View } from 'react-native';
import Svg, { Line, Path, Text as SvgText } from 'react-native-svg';
import { Sample } from '../brew/recorder';
import { Box, niceMax, seriesPath, thin } from './chart';
import { useTheme } from './theme';

/** Weight (left axis, g) and flow (right axis, g/s) against brew time. */
export function CurveChart({ curve, height = 180, width = 340 }: { curve: Sample[]; height?: number; width?: number }) {
  const t = useTheme();
  const box: Box = { w: width, h: height, padL: 34, padR: 30, padT: 8, padB: 18 };
  const pts = thin(curve, 400);
  const xMax = Math.max(30_000, niceMax(pts.length ? pts[pts.length - 1].t / 1000 : 30) * 1000);
  const wMax = niceMax(Math.max(10, ...pts.map((p) => p.w / 100)));
  const fMax = niceMax(Math.max(2, ...pts.map((p) => p.f / 100)));
  const wPath = seriesPath(pts, (p) => p.w / 100, box, xMax, 0, wMax);
  const fPath = seriesPath(pts, (p) => Math.max(0, p.f / 100), box, xMax, 0, fMax);
  const y = (frac: number) => box.padT + (1 - frac) * (box.h - box.padT - box.padB);
  return (
    <View accessibilityLabel="Weight and flow chart" style={{ width: '100%', aspectRatio: width / height }}>
      <Svg viewBox={`0 0 ${width} ${height}`} width="100%" height="100%">
        {[0, 0.5, 1].map((f) => <Line key={f} x1={box.padL} x2={width - box.padR} y1={y(f)} y2={y(f)} stroke={t.line} strokeWidth={1} />)}
        <SvgText x={box.padL - 4} y={y(1) + 4} fontSize={10} fill={t.weight} textAnchor="end">{wMax}</SvgText>
        <SvgText x={box.padL - 4} y={y(0) + 4} fontSize={10} fill={t.weight} textAnchor="end">0</SvgText>
        <SvgText x={width - box.padR + 4} y={y(1) + 4} fontSize={10} fill={t.flow}>{fMax}</SvgText>
        <SvgText x={box.padL} y={height - 4} fontSize={10} fill={t.sub}>0</SvgText>
        <SvgText x={width - box.padR} y={height - 4} fontSize={10} fill={t.sub} textAnchor="end">{Math.round(xMax / 1000)} s</SvgText>
        {fPath ? <Path d={fPath} stroke={t.flow} strokeWidth={1.5} fill="none" /> : null}
        {wPath ? <Path d={wPath} stroke={t.weight} strokeWidth={2.5} fill="none" /> : null}
      </Svg>
    </View>
  );
}
