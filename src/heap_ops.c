#include "codexion.h"

int	heap_push(t_heap *h, t_req r)
{
	if (h->size >= h->cap)
		return (1);
	h->data[h->size] = r;
	h->size++;
	heap_sift_up(h, h->size - 1);
	return (0);
}

/*
** Remove the request of coder `id` wherever it is in the heap: move the
** last element into its slot and restore the heap property both ways.
*/
void	heap_remove(t_heap *h, int id)
{
	int	i;

	i = 0;
	while (i < h->size && h->data[i].id != id)
		i++;
	if (i >= h->size)
		return ;
	h->size--;
	if (i == h->size)
		return ;
	h->data[i] = h->data[h->size];
	heap_sift_down(h, i);
	heap_sift_up(h, i);
}
