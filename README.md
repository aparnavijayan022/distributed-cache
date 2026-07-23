# Self-Healing Distributed Cache

A distributed, in-memory key-value cache built from scratch in C++ — implementing sharding, replication, failure detection, and automatic failover without relying on any pre-built distributed systems library (no Redis, no external CRDT/consensus libraries).

## What it does

This project simulates a small Redis Cluster-like system. Multiple cache nodes work together as one logical cluster:

- Data is **sharded** across nodes using **consistent hashing** with virtual nodes, so adding/removing a node only reshuffles a small fraction of keys (not the whole dataset).
- Every key is **replicated** to a backup node, so no single node failure causes data loss.
- Nodes **heartbeat** each other every 2 seconds to detect failures.
- If a node dies, requests for its keys **automatically fail over** to the replica — no manual intervention, no client-visible errors.
- When a node **rejoins**, it automatically **syncs missed data** from its peers before serving traffic again.
- TTL (time-to-live) expiry is supported and stays consistent across replicas.

## Proof it works

A chaos test script (`chaos_test.sh`) hammers the live cluster with 100 continuous SET/GET requests while a node is killed mid-run:
