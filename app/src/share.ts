import { File, Paths } from 'expo-file-system';
import * as Sharing from 'expo-sharing';
import { Alert } from 'react-native';

/** Write a CSV to the cache and open the Android share sheet (Drive, email, Files …). */
export async function shareCsv(name: string, text: string) {
  try {
    const f = new File(Paths.cache, name);
    if (f.exists) f.delete();
    f.create();
    f.write(text);
    if (!(await Sharing.isAvailableAsync())) return Alert.alert('Sharing is not available on this device');
    await Sharing.shareAsync(f.uri, { mimeType: 'text/csv', dialogTitle: name });
  } catch (e) {
    Alert.alert('Export failed', e instanceof Error ? e.message : String(e));
  }
}
