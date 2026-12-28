/**
 * @file rules.h
 * @brief The rules of CSV: where in a record a parser can be, what a byte can mean there, and
 *   what is done with it.
 */

#ifndef RULES_H
#define RULES_H

#include <state_machine.h>

/**
 * Where in a record the parser is.
 */
enum csv_parser_state {

  /**
   * Before the first byte of a record.
   */
  CSV_STATE_RECORD_START,

  /**
   * After a delimiter, before the first byte of the next cell.
   */
  CSV_STATE_CELL_START,

  /**
   * In a cell without quotes.
   */
  CSV_STATE_PLAIN,

  /**
   * Between the quotes of a cell.
   */
  CSV_STATE_QUOTED,

  /**
   * After a quote in a quoted cell: it ends the cell, unless another follows.
   */
  CSV_STATE_QUOTE_SEEN,

  /**
   * After a CR that ended the last cell: only an LF can follow.
   */
  CSV_STATE_LINE_END,

  /**
   * The number of states.
   */
  CSV_STATE_COUNT,
};

/**
 * What a byte means outside a quoted cell.
 */
enum csv_byte_kind {

  /**
   * The delimiter.
   */
  CSV_KIND_DELIMITER,

  /**
   * The quote.
   */
  CSV_KIND_QUOTE,

  /**
   * A CR.
   */
  CSV_KIND_CARRIAGE_RETURN,

  /**
   * An LF.
   */
  CSV_KIND_LINE_FEED,

  /**
   * Any other byte.
   */
  CSV_KIND_TEXT,

  /**
   * The number of kinds.
   */
  CSV_KIND_COUNT,
};

/**
 * What the parser does with a byte that it takes. The first action is 1, because 0 is
 * STATE_MACHINE_MISSING, the action of an entry that nobody wrote.
 */
enum csv_byte_action {

  /**
   * Add it to the cell.
   */
  CSV_ACTION_ADD = 1,

  /**
   * End the cell. The byte is in none.
   */
  CSV_ACTION_END_CELL,

  /**
   * Remember the line of an opening quote.
   */
  CSV_ACTION_OPEN_QUOTE,

  /**
   * Nothing but go to the next state.
   */
  CSV_ACTION_SKIP,
};

/**
 * The parser's rules as a state machine: its events are the kinds of a byte, and its
 * actions are what the parser does with one.
 */
extern const struct state_machine csv_internal_machine;

#endif // RULES_H
