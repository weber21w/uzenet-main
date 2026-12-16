#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../data/ArduGolfResumeFormat.h"

#define EEPROM_BYTES 2048u
#define UNLIMITED_WRITES 0xffffu

typedef struct
{
    uint8_t bytes[EEPROM_BYTES];
    uint16_t writes;
    uint16_t write_limit;
} eeprom_image;

typedef struct
{
    ag_round_record record;
    uint8_t active_slot;
    bool found;
} loaded_round;

static uint16_t crc16(const uint8_t *p, uint16_t n)
{
    uint16_t crc = 0xffffu;
    while(n--)
    {
        uint8_t x = (uint8_t)((crc >> 8) ^ *p++);
        x ^= x >> 4;
        crc = (uint16_t)((crc << 8) ^
            ((uint16_t)x << 12) ^ ((uint16_t)x << 5) ^ (uint16_t)x);
    }
    return crc;
}

static uint16_t record_crc(const ag_round_record *record)
{
    return crc16((const uint8_t*)record,
        (uint16_t)offsetof(ag_round_record, record_crc));
}

static bool record_valid(const ag_round_record *record)
{
    if(record->magic != AG_ROUND_RECORD_MAGIC ||
       record->version != AG_ROUND_RECORD_VERSION ||
       (record->flags & (uint8_t)~AG_ROUND_FLAG_ACTIVE) != 0u ||
       record->record_crc != record_crc(record))
        return false;
    if((record->flags & AG_ROUND_FLAG_ACTIVE) != 0u &&
       record->current_hole >= AG_ROUND_HOLES)
        return false;
    for(uint8_t i = 0u; i < AG_ROUND_HOLES; ++i)
        if(record->shots[i] > 99u)
            return false;
    return true;
}

static bool sequence_newer(uint16_t a, uint16_t b)
{
    return (int16_t)(a - b) > 0;
}

static void eeprom_write(eeprom_image *image, uint16_t address, uint8_t value)
{
    assert(address < EEPROM_BYTES);
    if(image->writes < image->write_limit)
        image->bytes[address] = value;
    ++image->writes;
}

static loaded_round load_round(const eeprom_image *image)
{
    loaded_round result;
    memset(&result, 0, sizeof(result));
    result.active_slot = 0xffu;
    for(uint8_t slot = 0u; slot < AG_ROUND_JOURNAL_SLOTS; ++slot)
    {
        ag_round_record candidate;
        const uint16_t address = (uint16_t)(AG_ROUND_JOURNAL_ADDRESS +
            (uint16_t)slot * AG_ROUND_RECORD_SIZE);
        memcpy(&candidate, image->bytes + address, sizeof(candidate));
        if(!record_valid(&candidate))
            continue;
        if(!result.found || sequence_newer(candidate.sequence,
                                           result.record.sequence))
        {
            result.record = candidate;
            result.active_slot = slot;
            result.found = true;
        }
    }
    return result;
}

static void commit_round(eeprom_image *image, const loaded_round *current,
                         bool active, uint8_t current_hole,
                         const uint8_t shots[AG_ROUND_HOLES])
{
    ag_round_record record;
    const uint16_t next_sequence = (uint16_t)(
        (current->found ? current->record.sequence : 0u) + 1u);
    const uint8_t target_slot = current->found ?
        (uint8_t)(current->active_slot ^ 1u) : 0u;
    const uint16_t address = (uint16_t)(AG_ROUND_JOURNAL_ADDRESS +
        (uint16_t)target_slot * AG_ROUND_RECORD_SIZE);

    record.magic = AG_ROUND_RECORD_MAGIC;
    record.version = AG_ROUND_RECORD_VERSION;
    record.flags = active ? AG_ROUND_FLAG_ACTIVE : 0u;
    record.sequence = next_sequence;
    record.current_hole = active ? current_hole : 0u;
    record.reserved = 0u;
    if(active)
        memcpy(record.shots, shots, sizeof(record.shots));
    else
        memset(record.shots, 0, sizeof(record.shots));
    record.record_crc = record_crc(&record);

    eeprom_write(image, address + 0u, 0u);
    eeprom_write(image, address + 1u, 0u);
    for(uint16_t i = 2u; i < AG_ROUND_RECORD_SIZE; ++i)
        eeprom_write(image, (uint16_t)(address + i), ((const uint8_t*)&record)[i]);
    eeprom_write(image, address + 0u,
                 (uint8_t)(AG_ROUND_RECORD_MAGIC & 0xffu));
    eeprom_write(image, address + 1u,
                 (uint8_t)(AG_ROUND_RECORD_MAGIC >> 8));
}

static void write_record_direct(eeprom_image *image, uint8_t slot,
                                uint16_t sequence, bool active,
                                uint8_t hole, uint8_t seed)
{
    ag_round_record record;
    memset(&record, 0, sizeof(record));
    record.magic = AG_ROUND_RECORD_MAGIC;
    record.version = AG_ROUND_RECORD_VERSION;
    record.flags = active ? AG_ROUND_FLAG_ACTIVE : 0u;
    record.sequence = sequence;
    record.current_hole = active ? hole : 0u;
    if(active)
        for(uint8_t i = 0u; i < hole; ++i)
            record.shots[i] = (uint8_t)(seed + i);
    record.record_crc = record_crc(&record);
    memcpy(image->bytes + AG_ROUND_JOURNAL_ADDRESS +
           (uint16_t)slot * AG_ROUND_RECORD_SIZE, &record, sizeof(record));
}

int main(void)
{
    _Static_assert(sizeof(ag_round_record) == 28u, "round layout");
    _Static_assert(AG_ROUND_JOURNAL_ADDRESS == 864u, "round address moved");
    _Static_assert(AG_ROUND_JOURNAL_END == 920u, "round journal end moved");
    _Static_assert(AG_ROUND_JOURNAL_END <= EEPROM_BYTES, "EEPROM overflow");

    eeprom_image image;
    memset(&image, 0xff, sizeof(image));
    image.write_limit = UNLIMITED_WRITES;
    assert(!load_round(&image).found);

    uint8_t shots[AG_ROUND_HOLES] = { 0 };
    loaded_round current = load_round(&image);
    commit_round(&image, &current, true, 0u, shots);
    current = load_round(&image);
    assert(current.found && current.active_slot == 0u);
    assert(current.record.flags == AG_ROUND_FLAG_ACTIVE);
    assert(current.record.current_hole == 0u);

    shots[0] = 2u;
    shots[1] = 4u;
    commit_round(&image, &current, true, 2u, shots);
    current = load_round(&image);
    assert(current.active_slot == 1u && current.record.sequence == 2u);
    assert(current.record.current_hole == 2u);
    assert(memcmp(current.record.shots, shots, sizeof(shots)) == 0);

    /* Every reset point while checkpointing resolves to old or new progress. */
    const eeprom_image baseline = image;
    uint8_t later[AG_ROUND_HOLES];
    memcpy(later, shots, sizeof(later));
    later[2] = 3u;
    eeprom_image count = baseline;
    count.writes = 0u;
    count.write_limit = UNLIMITED_WRITES;
    commit_round(&count, &current, true, 3u, later);
    assert(count.writes == (uint16_t)(AG_ROUND_RECORD_SIZE + 2u));
    for(uint16_t cut = 0u; cut <= count.writes; ++cut)
    {
        eeprom_image trial = baseline;
        trial.writes = 0u;
        trial.write_limit = cut;
        commit_round(&trial, &current, true, 3u, later);
        const loaded_round after = load_round(&trial);
        assert(after.found && (after.record.current_hole == 2u ||
                               after.record.current_hole == 3u));
    }

    /* Corrupting any newest byte falls back to the previous checkpoint. */
    loaded_round newest = load_round(&count);
    assert(newest.active_slot == 0u && newest.record.current_hole == 3u);
    for(uint16_t i = 0u; i < AG_ROUND_RECORD_SIZE; ++i)
    {
        eeprom_image corrupt = count;
        const uint16_t address = (uint16_t)(AG_ROUND_JOURNAL_ADDRESS +
            (uint16_t)newest.active_slot * AG_ROUND_RECORD_SIZE + i);
        corrupt.bytes[address] ^= 1u;
        const loaded_round fallback = load_round(&corrupt);
        assert(fallback.found && fallback.record.current_hole == 2u);
    }

    /* Completion writes a valid inactive tombstone; cuts retain active/ended. */
    const eeprom_image active_baseline = count;
    const loaded_round active = load_round(&active_baseline);
    eeprom_image finished = active_baseline;
    finished.writes = 0u;
    finished.write_limit = UNLIMITED_WRITES;
    commit_round(&finished, &active, false, 0u, later);
    loaded_round ended = load_round(&finished);
    assert(ended.found && ended.record.flags == 0u);
    for(uint16_t cut = 0u; cut <= finished.writes; ++cut)
    {
        eeprom_image trial = active_baseline;
        trial.writes = 0u;
        trial.write_limit = cut;
        commit_round(&trial, &active, false, 0u, later);
        const loaded_round after = load_round(&trial);
        assert(after.found);
        assert(after.record.flags == AG_ROUND_FLAG_ACTIVE ||
               after.record.flags == 0u);
    }

    /* The round journal must not alter scores, audio, or score-journal bytes. */
    for(uint16_t i = AG_SCORE_EEPROM_ADDRESS; i < AG_ROUND_JOURNAL_ADDRESS; ++i)
    {
        assert(image.bytes[i] == 0xffu);
        assert(finished.bytes[i] == 0xffu);
    }

    /* 16-bit sequence ordering remains correct across wrap. */
    eeprom_image wrap;
    memset(&wrap, 0xff, sizeof(wrap));
    write_record_direct(&wrap, 0u, 0xffffu, true, 5u, 2u);
    write_record_direct(&wrap, 1u, 0u, true, 6u, 3u);
    const loaded_round wrapped = load_round(&wrap);
    assert(wrapped.active_slot == 1u && wrapped.record.sequence == 0u);
    assert(wrapped.record.current_hole == 6u);

    puts("PASS round resume journal, tombstone, corruption fallback, and power-cut safety");
    return 0;
}
