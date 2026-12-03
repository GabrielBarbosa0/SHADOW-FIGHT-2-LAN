package com.sf2.lan;

import java.io.ByteArrayOutputStream;
import java.io.DataOutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.Locale;

/** Nivel e loadouts explícitos escolhidos uma unica vez pela autoridade da sala. */
final class LanMatchConfig {
    private static final int VERSION = 3;
    private static final int HEADER_SIZE = 18;
    private static final int MAX_ITEM_BYTES = 32;
    private static final int ITEM_FIELD_COUNT = 8;

    final int matchLevel;
    final long seed;
    final LanEquipmentPreset playerOne;
    final LanEquipmentPreset playerTwo;

    LanMatchConfig(int matchLevel, long seed, LanEquipmentPreset playerOne,
        LanEquipmentPreset playerTwo) {
        if (matchLevel < 1 || matchLevel > 52 || seed == 0 || playerOne == null || playerTwo == null) {
            throw new IllegalArgumentException("configuracao de partida fora do intervalo");
        }
        this.matchLevel = matchLevel;
        this.seed = seed;
        this.playerOne = playerOne;
        this.playerTwo = playerTwo;
    }

    byte[] encode() throws Exception {
        byte[][] fields = {
            encodeItem(playerOne.weapon), encodeItem(playerOne.armor), encodeItem(playerOne.helm),
            encodeItem(playerOne.magic), encodeItem(playerTwo.weapon), encodeItem(playerTwo.armor),
            encodeItem(playerTwo.helm), encodeItem(playerTwo.magic)
        };
        int size = HEADER_SIZE;
        for (byte[] field : fields) size += field.length;
        ByteArrayOutputStream bytes = new ByteArrayOutputStream(size);
        try (DataOutputStream output = new DataOutputStream(bytes)) {
            output.writeByte(VERSION);
            output.writeByte(matchLevel);
            output.writeLong(seed);
            for (byte[] field : fields) output.writeByte(field.length);
            for (byte[] field : fields) output.write(field);
        }
        return bytes.toByteArray();
    }

    static LanMatchConfig decode(byte[] payload) {
        ByteBuffer input = ByteBuffer.wrap(payload).order(ByteOrder.BIG_ENDIAN);
        if (input.remaining() < HEADER_SIZE || (input.get() & 0xff) != VERSION) {
            throw new IllegalArgumentException("versao de configuracao de partida invalida");
        }
        int level = input.get() & 0xff;
        long seed = input.getLong();
        int[] sizes = new int[ITEM_FIELD_COUNT];
        int fieldsSize = 0;
        for (int index = 0; index < sizes.length; index++) {
            sizes[index] = input.get() & 0xff;
            if (sizes[index] < 1 || sizes[index] > MAX_ITEM_BYTES) {
                throw new IllegalArgumentException("tamanho dos equipamentos da partida invalido");
            }
            fieldsSize += sizes[index];
        }
        if (input.remaining() != fieldsSize) {
            throw new IllegalArgumentException("payload dos equipamentos da partida invalido");
        }
        String[] fields = new String[ITEM_FIELD_COUNT];
        for (int index = 0; index < fields.length; index++) {
            fields[index] = readItem(input, sizes[index]);
        }
        return new LanMatchConfig(level, seed,
            new LanEquipmentPreset(fields[0], fields[1], fields[2], fields[3]),
            new LanEquipmentPreset(fields[4], fields[5], fields[6], fields[7]));
    }

    long fingerprint() {
        try {
            byte[] digest = MessageDigest.getInstance("SHA-256").digest(encode());
            long value = ByteBuffer.wrap(Arrays.copyOf(digest, 8)).order(ByteOrder.BIG_ENDIAN).getLong();
            return value == 0 ? 1 : value;
        } catch (Exception error) {
            throw new IllegalStateException("SHA-256 indisponivel", error);
        }
    }

    LanEquipmentPreset loadoutForRole(int role) {
        return role == 1 ? playerOne : playerTwo;
    }

    LanEquipmentPreset remoteLoadoutForRole(int role) {
        return role == 1 ? playerTwo : playerOne;
    }

    String toJson() {
        return String.format(Locale.ROOT,
            "{\"level\":%d,\"seed\":\"%s\",\"fingerprint\":\"%016x\"," +
                "\"playerOne\":%s,\"playerTwo\":%s}",
            matchLevel, Long.toUnsignedString(seed), fingerprint(),
            loadoutJson(playerOne), loadoutJson(playerTwo));
    }

    private static String loadoutJson(LanEquipmentPreset value) {
        return String.format(Locale.ROOT,
            "{\"weapon\":\"%s\",\"armor\":\"%s\",\"helm\":\"%s\",\"magic\":\"%s\"}",
            value.weapon, value.armor, value.helm, value.magic);
    }

    private static byte[] encodeItem(String value) {
        byte[] encoded = value.getBytes(StandardCharsets.US_ASCII);
        if (encoded.length < 1 || encoded.length > MAX_ITEM_BYTES) {
            throw new IllegalArgumentException("ID de equipamento invalido");
        }
        return encoded;
    }

    private static String readItem(ByteBuffer input, int size) {
        byte[] encoded = new byte[size];
        input.get(encoded);
        return new String(encoded, StandardCharsets.US_ASCII);
    }
}
