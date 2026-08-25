#include "qbuffer.h"

void qbufferInit(void)
{
}

bool qbufferCreate(qbuffer_t *p_node, uint8_t *p_buf, uint32_t length)
{
  if (p_node == NULL || p_buf == NULL || length < 2U)
  {
    return false;
  }

  p_node->in = 0U;
  p_node->out = 0U;
  p_node->len = length;
  p_node->p_buf = p_buf;
  return true;
}

uint32_t qbufferAvailable(const qbuffer_t *p_node)
{
  if (p_node == NULL || p_node->p_buf == NULL)
  {
    return 0U;
  }
  return (p_node->in + p_node->len - p_node->out) % p_node->len;
}

bool qbufferWrite(qbuffer_t *p_node, const uint8_t *p_data, uint32_t length)
{
  if (p_node == NULL || p_data == NULL || p_node->p_buf == NULL || p_node->len < 2U ||
      length > (p_node->len - 1U - qbufferAvailable(p_node)))
  {
    return false;
  }

  for (uint32_t i = 0U; i < length; i++)
  {
    uint32_t next = (p_node->in + 1U) % p_node->len;
    p_node->p_buf[p_node->in] = p_data[i];
    p_node->in = next;
  }
  return true;
}

bool qbufferRead(qbuffer_t *p_node, uint8_t *p_data, uint32_t length)
{
  if (p_node == NULL || p_data == NULL || qbufferAvailable(p_node) < length)
  {
    return false;
  }

  for (uint32_t i = 0U; i < length; i++)
  {
    p_data[i] = p_node->p_buf[p_node->out];
    p_node->out = (p_node->out + 1U) % p_node->len;
  }
  return true;
}

void qbufferFlush(qbuffer_t *p_node)
{
  if (p_node != NULL)
  {
    p_node->out = p_node->in;
  }
}
