package com.sf2.lan;

import android.graphics.Path;
import android.graphics.RectF;

/** Minimal SVG path parser for the Lucide icons bundled with the LAN lobby. */
final class MiniSvgPathParser {
    private final String source;
    private int offset;
    private final Path path = new Path();
    private float x, y, startX, startY, controlX, controlY;

    private MiniSvgPathParser(String source) {
        this.source = source == null ? "" : source;
    }

    static Path createPath(String source) {
        return new MiniSvgPathParser(source).parse();
    }

    private Path parse() {
        char command = 0;
        while (true) {
            skipSeparators();
            if (offset >= source.length()) return path;
            char next = source.charAt(offset);
            if (isCommand(next)) {
                command = next;
                offset++;
            } else if (command == 0) {
                offset++;
                continue;
            }
            if (command == 'Z' || command == 'z') {
                path.close();
                x = startX;
                y = startY;
                controlX = x;
                controlY = y;
                command = 0;
                continue;
            }
            int count = parameterCount(command);
            boolean firstMove = true;
            while (hasNumber()) {
                float[] values = new float[count];
                for (int i = 0; i < count; i++) values[i] = readFloat();
                execute(command, values);
                if ((command == 'M' || command == 'm') && firstMove) {
                    command = command == 'M' ? 'L' : 'l';
                    count = 2;
                    firstMove = false;
                }
                skipSeparators();
                if (offset >= source.length() || isCommand(source.charAt(offset))) break;
            }
        }
    }

    private void execute(char command, float[] p) {
        boolean relative = Character.isLowerCase(command);
        switch (Character.toUpperCase(command)) {
            case 'M':
                x = relative ? x + p[0] : p[0];
                y = relative ? y + p[1] : p[1];
                path.moveTo(x, y);
                startX = x;
                startY = y;
                break;
            case 'L':
                x = relative ? x + p[0] : p[0];
                y = relative ? y + p[1] : p[1];
                path.lineTo(x, y);
                break;
            case 'H':
                x = relative ? x + p[0] : p[0];
                path.lineTo(x, y);
                break;
            case 'V':
                y = relative ? y + p[0] : p[0];
                path.lineTo(x, y);
                break;
            case 'C': {
                float c1x = relative ? x + p[0] : p[0];
                float c1y = relative ? y + p[1] : p[1];
                float c2x = relative ? x + p[2] : p[2];
                float c2y = relative ? y + p[3] : p[3];
                float endX = relative ? x + p[4] : p[4];
                float endY = relative ? y + p[5] : p[5];
                path.cubicTo(c1x, c1y, c2x, c2y, endX, endY);
                controlX = c2x;
                controlY = c2y;
                x = endX;
                y = endY;
                return;
            }
            case 'A': {
                float endX = relative ? x + p[5] : p[5];
                float endY = relative ? y + p[6] : p[6];
                arcTo(path, x, y, endX, endY, Math.abs(p[0]), Math.abs(p[1]),
                    p[2], p[3] != 0f, p[4] != 0f);
                x = endX;
                y = endY;
                break;
            }
            default:
                break;
        }
        controlX = x;
        controlY = y;
    }

    private static void arcTo(Path path, float x0, float y0, float x1, float y1,
        float rx, float ry, float rotation, boolean largeArc, boolean sweep) {
        if (rx == 0f || ry == 0f || Math.abs(rotation) > .001f
            || Math.abs(rx - ry) > .001f) {
            path.lineTo(x1, y1);
            return;
        }
        float dx = x1 - x0;
        float dy = y1 - y0;
        float chord = (float) Math.hypot(dx, dy);
        if (chord == 0f) return;
        float radius = Math.max(rx, chord / 2f);
        float half = chord / 2f;
        float height = (float) Math.sqrt(Math.max(0f, radius * radius - half * half));
        float nx = -dy / chord;
        float ny = dx / chord;
        float sign = largeArc == sweep ? -1f : 1f;
        float cx = (x0 + x1) / 2f + sign * height * nx;
        float cy = (y0 + y1) / 2f + sign * height * ny;
        float start = (float) Math.toDegrees(Math.atan2(y0 - cy, x0 - cx));
        float end = (float) Math.toDegrees(Math.atan2(y1 - cy, x1 - cx));
        float angle = end - start;
        if (sweep && angle < 0f) angle += 360f;
        if (!sweep && angle > 0f) angle -= 360f;
        if (largeArc && Math.abs(angle) < 180f) angle += sweep ? 360f : -360f;
        if (!largeArc && Math.abs(angle) > 180f) angle += sweep ? -360f : 360f;
        path.arcTo(new RectF(cx - radius, cy - radius, cx + radius, cy + radius),
            start, angle, false);
    }

    private int parameterCount(char command) {
        switch (Character.toUpperCase(command)) {
            case 'H': case 'V': return 1;
            case 'M': case 'L': return 2;
            case 'C': return 6;
            case 'A': return 7;
            default: throw new IllegalArgumentException("Unsupported SVG command: " + command);
        }
    }

    private boolean hasNumber() {
        skipSeparators();
        if (offset >= source.length()) return false;
        char c = source.charAt(offset);
        return c == '-' || c == '+' || c == '.' || (c >= '0' && c <= '9');
    }

    private float readFloat() {
        skipSeparators();
        int start = offset;
        boolean exponent = false;
        boolean decimal = false;
        while (offset < source.length()) {
            char c = source.charAt(offset);
            if (c >= '0' && c <= '9') {
                offset++;
            } else if (c == '.' && !decimal && !exponent) {
                decimal = true;
                offset++;
            } else if ((c == 'e' || c == 'E') && !exponent) {
                exponent = true;
                offset++;
                if (offset < source.length()
                    && (source.charAt(offset) == '+' || source.charAt(offset) == '-')) offset++;
            } else if ((c == '+' || c == '-') && offset == start) {
                offset++;
            } else {
                break;
            }
        }
        if (start == offset) return 0f;
        return Float.parseFloat(source.substring(start, offset));
    }

    private void skipSeparators() {
        while (offset < source.length()) {
            char c = source.charAt(offset);
            if (c == ',' || Character.isWhitespace(c)) offset++;
            else break;
        }
    }

    private boolean isCommand(char c) {
        return c == 'M' || c == 'm' || c == 'L' || c == 'l'
            || c == 'H' || c == 'h' || c == 'V' || c == 'v'
            || c == 'C' || c == 'c' || c == 'A' || c == 'a'
            || c == 'Z' || c == 'z';
    }
}
