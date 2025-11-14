# MapReduce Word Count Framework (pthreads)

A simplified MapReduce framework implementation for word counting using pthreads in C++17. This project demonstrates parallel processing concepts by distributing text file processing across multiple mapper and reducer threads.

## Overview

This implementation provides a multi-threaded word counting system that mimics the MapReduce programming model. The framework splits a large text file into chunks, processes them in parallel using mapper threads, and aggregates results using reducer threads to produce a final word frequency count.

## Architecture

The framework consists of three main components:

1. **Master Thread**: The main thread that orchestrates the entire MapReduce process
2. **Mapper Threads**: Worker threads that process file chunks and count words locally
3. **Reducer Threads**: Worker threads that aggregate word counts from all mappers

### MapReduce Workflow

```
┌─────────────────────────────────────────────────────────────┐
│                    Master Thread                             │
│  1. Split input file into M chunks                          │
│  2. Launch M mapper threads                                 │
│  3. Wait for mappers to complete                            │
│  4. Collect all unique keys (words)                         │
│  5. Partition keys across R reducers (hash-based)           │
│  6. Launch R reducer threads                                │
│  7. Wait for reducers to complete                           │
│  8. Merge reducer outputs and display results               │
└─────────────────────────────────────────────────────────────┘
         │                    │                    │
         ▼                    ▼                    ▼
    ┌─────────┐         ┌─────────┐         ┌─────────┐
    │Mapper 1 │         │Mapper 2 │   ...   │Mapper M │
    │Process  │         │Process  │         │Process  │
    │Chunk 1  │         │Chunk 2  │         │Chunk M  │
    └─────────┘         └─────────┘         └─────────┘
         │                    │                    │
         └────────────────────┼────────────────────┘
                              │
                              ▼
                    ┌─────────────────┐
                    │  All Mapper     │
                    │  Output Maps    │
                    └─────────────────┘
                              │
         ┌────────────────────┼────────────────────┐
         ▼                    ▼                    ▼
    ┌─────────┐         ┌─────────┐         ┌─────────┐
    │Reducer 1│         │Reducer 2│   ...   │Reducer R│
    │Keys:    │         │Keys:    │         │Keys:    │
    │hash%R=0 │         │hash%R=1 │         │hash%R=R │
    └─────────┘         └─────────┘         └─────────┘
         │                    │                    │
         └────────────────────┼────────────────────┘
                              │
                              ▼
                    ┌─────────────────┐
                    │  Final Word     │
                    │  Count Results  │
                    └─────────────────┘
```

## Features

- **Parallel Processing**: Utilizes multiple threads for concurrent file processing
- **Smart Chunking**: File chunks are aligned to word boundaries to avoid splitting words
- **Hash-based Partitioning**: Keys are distributed to reducers using hash-based partitioning
- **Word Normalization**: Converts words to lowercase and handles apostrophes
- **Sorted Output**: Results are sorted by frequency (descending) and alphabetically for ties
- **Top-N Display**: Shows the top 50 most frequent words by default

## Requirements

- **Compiler**: GCC or Clang with C++17 support
- **OS**: Linux, macOS, or any Unix-like system with pthread support
- **Build Tools**: Make

## Build Instructions

### Compile the project:

```bash
make
```

This will create an executable named `wordcount`.

### Clean build artifacts:

```bash
make clean
```

## Usage

### Basic Syntax

```bash
./wordcount <input-file> <num-mappers> <num-reducers>
```

### Parameters

- `<input-file>`: Path to the text file to process
- `<num-mappers>`: Number of mapper threads to use (must be > 0)
- `<num-reducers>`: Number of reducer threads to use (must be > 0)

### Examples

**Process a file with 4 mappers and 2 reducers:**
```bash
./wordcount data/sample.txt 4 2
```

**Process a large file with 8 mappers and 4 reducers:**
```bash
./wordcount large_text.txt 8 4
```

**Using the convenience script:**
```bash
./run.sh <num-mappers> <num-reducers>
```

The script automatically uses `data/sample.txt` as input:
```bash
./run.sh 4 2
```

## Output Format

The program outputs the top 50 most frequent words in the following format:

```
word<TAB>count
```

Words are sorted by:
1. **Frequency** (descending): Most frequent words first
2. **Alphabetically** (ascending): For words with the same frequency

### Example Output

```
the	7
her	5
of	5
and	4
a	3
or	3
she	3
was	3
alice	2
as	2
...
```

## Implementation Details

### File Chunking

The master thread splits the input file into approximately equal-sized chunks. To avoid splitting words across chunk boundaries, the chunking algorithm:

1. Calculates approximate chunk size: `filesize / num_mappers`
2. Adjusts chunk boundaries to align with whitespace characters
3. Ensures no word is split between chunks

### Mapper Phase

Each mapper thread:
1. Reads its assigned file chunk
2. Tokenizes the text into words
3. Normalizes words (lowercase, handles apostrophes)
4. Counts word occurrences in a local hash map
5. Returns the local count map

### Reducer Phase

The reducer phase involves:

1. **Key Collection**: All unique words from all mapper outputs are collected
2. **Partitioning**: Words are assigned to reducers using hash-based partitioning:
   ```cpp
   reducer_id = hash(word) % num_reducers
   ```
3. **Aggregation**: Each reducer sums counts for its assigned words across all mapper outputs
4. **Merging**: Final results from all reducers are merged

### Word Normalization

Words are normalized by:
- Converting to lowercase
- Allowing alphanumeric characters and apostrophes
- Trimming leading/trailing non-word characters

## Project Structure

```
MapReduce-WordCount-pthread/
├── src/
│   ├── main.cpp          # Main implementation (master, mapper, reducer)
│   └── utils.h           # Utility structures and function declarations
├── data/
│   └── sample.txt        # Sample input file
├── Makefile              # Build configuration
├── run.sh                # Convenience run script
└── README.md             # This file
```

## Code Structure

### Key Components

- **`MapperArg`**: Structure passed to mapper threads containing file info and chunk boundaries
- **`ReducerArg`**: Structure passed to reducer threads containing mapper outputs and assigned keys
- **`Chunk`**: Structure representing a file chunk (start and end byte positions)
- **`CountMap`**: Type alias for `unordered_map<string, uint64_t>` storing word counts

### Thread Functions

- **`mapper_thread()`**: Processes a file chunk and counts words
- **`reducer_thread()`**: Aggregates word counts for assigned keys

## Performance Considerations

- **Thread Count**: Optimal thread count depends on CPU cores and I/O characteristics
- **Chunk Size**: Larger files benefit from more mappers, but too many threads can cause overhead
- **Memory**: Each mapper maintains its own count map; large vocabularies increase memory usage

## Limitations

- Maximum of 50 words displayed in output (hardcoded)
- Single file processing (no directory support)
- No distributed processing (single-machine only)
- Basic word tokenization (no advanced NLP features)

## Future Enhancements

Potential improvements:
- Configurable output limit
- Support for multiple input files
- More sophisticated word tokenization
- Performance metrics and timing information
- Command-line options for configuration

## License

This is an educational project demonstrating MapReduce concepts using pthreads.

## Author

Educational implementation for learning parallel processing and MapReduce patterns.
