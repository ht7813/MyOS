#!/bin/bash

CONFIG_FILE="${1:-.config}"
OUTPUT_FILE="${2:-generated/config.h}"

[ ! -f "$CONFIG_FILE" ] && { echo "Error: $CONFIG_FILE not found"; exit 1; }

mkdir -p "$(dirname "$OUTPUT_FILE")"

cat > "$OUTPUT_FILE" << 'HEADER'
#ifndef __GEN_CONFIG_H__
#define __GEN_CONFIG_H__

HEADER

while IFS= read -r line; do
    line=$(echo "$line" | tr -d '\r' | sed 's/^[[:space:]]*//;s/[[:space:]]*$//')
    [ -z "$line" ] && continue

    if [[ "$line" =~ ^#[[:space:]]+(CONFIG_[A-Za-z0-9_]+)[[:space:]]+is[[:space:]]+not[[:space:]]+set$ ]]; then
        echo "#define ${BASH_REMATCH[1]} 0"
        continue
    fi

    if [[ "$line" =~ ^(CONFIG_[A-Za-z0-9_]+)=(.*)$ ]]; then
        key="${BASH_REMATCH[1]}"
        val="${BASH_REMATCH[2]}"

        case "$val" in
            y) echo "#define $key 1" ;;
            n) echo "#define $key 0" ;;
            m) echo "#define $key 2" ;;
            \"*\") echo "#define $key $val" ;;
            \'*\') echo "#define $key $val" ;;
            [0-9]*) echo "#define $key $val" ;;
            "") echo "#define $key 0" ;;
            *) echo "#define $key \"$val\"" ;;
        esac
    fi
done < "$CONFIG_FILE"

cat >> "$OUTPUT_FILE" << 'FOOTER'

#endif // __GEN_CONFIG_H__
FOOTER

echo "Done: $OUTPUT_FILE"
