#!/bin/bash

TOTAL=100
SUCCESS=0
FAILED=0

echo "Starting chaos test: $TOTAL requests against the cluster..."
echo "Kill a node in another terminal any time during this run!"
echo ""

for i in $(seq 1 $TOTAL); do
    KEY="chaoskey$i"
    VALUE="value$i"

    SET_RESULT=$(echo "SET $KEY $VALUE" | timeout 2 nc localhost 9001)
    GET_RESULT=$(echo "GET $KEY" | timeout 2 nc localhost 9001)

    if [[ "$SET_RESULT" == "OK" && "$GET_RESULT" == "$VALUE" ]]; then
        SUCCESS=$((SUCCESS+1))
        echo "[$i] OK  (key=$KEY)"
    else
        FAILED=$((FAILED+1))
        echo "[$i] FAIL (key=$KEY, set='$SET_RESULT', get='$GET_RESULT')"
    fi

    sleep 0.2
done

echo ""
echo "=== Chaos test complete ==="
echo "Success: $SUCCESS / $TOTAL"
echo "Failed:  $FAILED / $TOTAL"
