package org.easyrpg.player.settings;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;

import org.junit.Test;

public class IniFileTest {
    @Test
    public void savePreservesFastForwardMediaPlayerKeys() throws Exception {
        Path path = Files.createTempFile("easyrpg-config-", ".ini");
        try {
            String config = "[Video]\n"
                + "Fullscreen=1\n"
                + "\n"
                + "[Player]\n"
                + "ExtraFastForwardBgm=1\n"
                + "ExtraFastForwardSe=0\n"
                + "ExtraFastForwardMovie=1\n"
                + "UnknownPlayerKey=keep\n"
                + "[Input]\n"
                + "SpeedModifierA=43.8\n";
            Files.write(path, config.getBytes(StandardCharsets.UTF_8));

            IniFile ini = new IniFile(path.toFile());
            ini.set("Video", "Fullscreen", false);
            assertTrue(ini.save());

            IniFile reloaded = new IniFile(path.toFile());
            assertTrue(reloaded.getBoolean("Player", "ExtraFastForwardBgm", false));
            assertFalse(reloaded.getBoolean("Player", "ExtraFastForwardSe", true));
            assertTrue(reloaded.getBoolean("Player", "ExtraFastForwardMovie", false));
            assertEquals("keep", reloaded.getString("Player", "UnknownPlayerKey", ""));
            assertFalse(reloaded.getBoolean("Video", "Fullscreen", true));
            assertEquals(43.8, reloaded.input.getDouble("SpeedModifierA", 3.0), 0.0001);

            reloaded.input.set("SpeedModifierA", "12.7");
            assertTrue(reloaded.save());
            IniFile fractional = new IniFile(path.toFile());
            assertEquals(12.7, fractional.input.getDouble("SpeedModifierA", 3.0), 0.0001);
        } finally {
            Files.deleteIfExists(path);
        }
    }
}
